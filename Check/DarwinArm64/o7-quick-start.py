#!/usr/bin/env python3
"""Extract the externally supplied Micro Quick-Start lists and audit their output."""
import importlib.util
import json
from pathlib import Path
import re
import struct
import sys
import zipfile


def prepare(repo, image, archive, manifest):
    spec = importlib.util.spec_from_file_location('odc', repo/'Dev/Arm64/export-foundation.py')
    odc = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(odc)
    lists = {}
    with zipfile.ZipFile(archive) as z:
        doc = image/'Micro'/'QuickStart-test.odc'
        doc.write_bytes(z.read('Micro/Docu/Quick-Start.odc'))
        text = odc.read(doc)
        doc.unlink()
        for target, body in re.findall(r'O7ARMv([67])MP\.Compile\s+([^\ufffc]+)', text):
            args = body.split()
            if target in lists or not args or any(not re.fullmatch(r'Micro[A-Za-z][A-Za-z0-9]*/s', arg) for arg in args):
                raise ValueError(f'Unexpected Quick-Start ARMv{target}M list')
            names = [arg[:-2] for arg in args]
            if len(set(names)) != len(names):
                raise ValueError(f'Duplicate module in ARMv{target}M list')
            lists[target] = names
            for name in names:
                path = 'Micro/Files/'+name[5:]+'.odc'
                (image/path).write_bytes(z.read(path))
        if set(lists) != {'6', '7'}:
            raise ValueError('Both Quick-Start commands are required')
    # Generate the complete, ordered Commander argument rather than transcribing
    # the list into a hand-maintained regression. Whitespace separates names.
    source = ['MODULE NativeO7ListData;', 'IMPORT TextModels;',
              'PROCEDURE Append(w: TextModels.Writer; IN s: ARRAY OF CHAR);',
              'VAR i: INTEGER;',
              'BEGIN FOR i:=0 TO LEN(s$)-1 DO w.WriteChar(s[i]) END;',
              ' w.WriteChar(TextModels.line) END Append;',
              'PROCEDURE Fill*(w: TextModels.Writer; target: INTEGER);',
              'BEGIN IF target=6 THEN']
    for target in ('6', '7'):
        if target == '7':
            source.append(' ELSE')
        source.extend(f'  Append(w,"{name}/s");' for name in lists[target])
    source.extend([' END', 'END Fill;', 'END NativeO7ListData.'])
    (image/'NativeO7ListData.cp').write_text('\n'.join(source)+'\n')
    manifest.write_text(json.dumps(lists, indent=2)+'\n')
    print('Quick-Start lists:', ', '.join(f'ARMv{t}M: {len(n)} modules' for t,n in lists.items()))


class Reader:
    def __init__(self, path):
        self.path = path
        self.data = path.read_bytes()
        self.pos = 0

    def take(self, n):
        if n < 0 or self.pos+n > len(self.data):
            raise ValueError(f'{self.path}: truncated section at {self.pos}')
        start = self.pos
        self.pos += n
        return self.data[start:self.pos]

    def word(self):
        return struct.unpack('<I', self.take(4))[0]

    def string(self):
        end = self.data.index(0, self.pos)
        return self.take(end-self.pos+1)[:-1].decode('ascii')

    def check(self, condition, message):
        if not condition:
            raise ValueError(f'{self.path}: {message}')


def audit(root, names, target, reference=None):
    paths = []
    keys = {}
    for name in names:
        p = root/(name[5:]+'.smb')
        paths.append(p)
        r = Reader(p)
        r.check(len(r.data) >= 12 and len(r.data)%4 == 0, 'invalid symbol file size')
        r.check(r.word() == 0, 'invalid symbol header')
        key = r.word()
        r.check(r.string() == name, 'symbol module name mismatch')
        r.check(r.take(1) == b'\x01', 'invalid symbol version')
        words = struct.unpack('<'+'I'*(len(r.data)//4), r.data)
        r.check((sum(words)-key)&0xffffffff == key, 'invalid symbol checksum')
        keys[name] = key

    imports_total = 0
    code_total = 0
    for name in names:
        p = root/(name[5:]+f'.a{target}m')
        paths.append(p)
        r = Reader(p)
        r.check(r.string() == name, 'object module name mismatch')
        r.check(r.word() == keys[name], 'object/symbol key mismatch')
        r.check(r.take(1) == b'\x01', 'invalid object version')
        size = r.word()
        imports = 0
        while imported := r.string():
            r.check(r.word() == keys.get(imported), f'import key mismatch: {imported}')
            imports += 1
        td = r.word()
        r.check(td%4 == 0, 'unaligned type descriptors')
        r.take(td)
        variables = r.word()
        strings = r.word()
        r.check(strings%4 == 0, 'unaligned strings')
        r.take(strings)
        words = r.word()
        r.check(words > 0, 'empty code')
        r.take(words*4)
        commands = 4
        while command := r.string():
            r.word()
            commands += ((len(command)+4)//4)*4+4
        entries = r.word()
        r.check(entries > 0, 'missing body entry')
        r.take(entries*4)
        pointers = 0
        while (v := r.word()) != 0xffffffff:
            r.check(v < td+variables, 'pointer offset outside data')
            pointers += 1
        r.take(16)  # three fixup origins and module body entry
        r.check(r.take(1) == b'O' and r.pos == len(r.data), 'invalid object footer')
        r.check(size == td+variables+strings+commands+4*(words+imports+entries+pointers+1), 'allocated size mismatch')
        imports_total += imports
        code_total += words*4
    if reference:
        for p in paths:
            if p.read_bytes() != (reference/p.name).read_bytes():
                raise ValueError(f'Nonreproducible result: {p}')
    print(f'ARMv{target}M: {len(names)} objects and {len(names)} symbols; {imports_total} import keys, {code_total} code bytes validated'
          + ('; byte-identical to reference' if reference else ''))


if __name__ == '__main__':
    if len(sys.argv) == 6 and sys.argv[1] == 'prepare':
        prepare(*map(Path,sys.argv[2:]))
    elif len(sys.argv) in (5,6) and sys.argv[1] == 'audit':
        manifest, root = map(Path,sys.argv[2:4])
        target = sys.argv[4]
        audit(root, json.loads(manifest.read_text())[target], target, Path(sys.argv[5]) if len(sys.argv)==6 else None)
    else:
        sys.exit('Usage: o7-quick-start.py prepare REPO IMAGE O7.zip MANIFEST | audit MANIFEST FILES TARGET [REFERENCE_FILES]')
