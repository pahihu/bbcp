"""Link processor-13 OCF modules and emit a relocatable bootstrap image.
Synthetic addresses are used only during link-time evaluation.
"""
import pathlib
import re
import struct
import sys

root = pathlib.Path(sys.argv[1])
bridge = pathlib.Path(sys.argv[2]).read_text()
foreign = {name: 0x900000000 + 16*i for i, name in
           enumerate(re.findall(r'^    ENTRY\((\w+)\)', bridge, re.M))}
foreign_sites = []
pointer_sites = set()
segments = {}
modules = {}


def read(addr, fmt="<Q"):
    size = struct.calcsize(fmt)
    for base, data in segments.items():
        if base <= addr and addr + size <= base + len(data):
            return struct.unpack_from(fmt, data, addr-base)[0]
    raise AssertionError(f"unmapped read {addr:#x}")


def write(addr, val):
    pointer_sites.add(addr)
    for base, data in segments.items():
        if base <= addr and addr+8 <= base+len(data):
            struct.pack_into("<Q", data, addr-base, val)
            return
    raise AssertionError(f"unmapped write {addr:#x}")


def cstring(addr):
    for base, data in segments.items():
        if base <= addr < base+len(data):
            start = addr-base
            return data[start:data.index(0, start)].decode()
    raise AssertionError(f"unmapped string {addr:#x}")


class Module:
    def __init__(self, path, base):
        self.blob = path.read_bytes()
        magic, proc, hs, ms, ds, cs, vs = struct.unpack_from("<7I", self.blob)
        assert (magic, proc) == (0x6f4f4346, 13)
        self.pos = 28
        count = self.num()
        self.name = self.name_at_pos()
        self.imports = [self.name_at_pos() for _ in range(count)]
        assert self.pos <= hs
        self.bases = [base + 0x100000*i for i in range(4)]
        self.sizes = [ms, ds, cs, vs]
        assert all(size < 0x100000 for size in self.sizes)
        assert self.name not in modules
        self.meta, self.desc, self.code, self.vars = self.bases
        self.pos = hs
        for addr, size in zip(self.bases[:3], self.sizes[:3]):
            assert size < 0x100000 and self.pos+size <= len(self.blob)
            segments[addr] = bytearray(self.blob[self.pos:self.pos+size])
            self.pos += size
        segments[self.vars] = bytearray(vs)
        self.patched = set()
        # Allocation chains precede the four section chains. Kernel is
        # self-referential; defer those two until its exports are available.
        self.alloc = [self.chain(), self.chain()]
        for addr in self.bases:
            self.fix(self.chain(), addr)
        assert read(self.desc+80) == self.code
        assert read(self.desc+88) == self.vars
        assert read(self.desc+56, "<I") == count
        assert cstring(self.desc+152) == self.name
        names, exports = read(self.desc+120), read(self.desc+144)
        self.named, self.anon = {}, {}
        n = read(exports, "<I")
        assert n < 10000
        for i in range(n):
            p = exports+4+24*i
            fp, off, ident, ref = (read(p, "<i"), read(p+4, "<i"),
                                   read(p+8, "<I"), read(p+16))
            name = cstring(names+(ident >> 8))
            (self.named if name else self.anon)[name if name else off] = (fp, off, ident, ref)
        modules[self.name] = self

    def num(self):
        val = shift = 0
        for _ in range(5):
            b = self.blob[self.pos]
            self.pos += 1
            val |= (b & 127) << shift
            shift += 7
            if not b & 128:
                return val-(1 << shift) if b & 64 else val
        raise AssertionError("bad signed number")

    def name_at_pos(self):
        end = self.blob.index(0, self.pos)
        name = self.blob[self.pos:end].decode()
        self.pos = end+1
        return name

    def chain(self):
        result = []
        link = self.num()
        while link:
            offset = self.num()
            while link:
                ms, ds, cs = self.sizes[:3]
                if link > 0:
                    assert link+8 <= cs and link % 8 == 0
                    site = self.code+link
                elif -link < ms:
                    assert -link+8 <= ms
                    site = self.meta-link
                else:
                    assert -link-ms+8 <= ds
                    site = self.desc-link-ms
                assert site not in self.patched
                self.patched.add(site)
                word = read(site, "<I")
                kind, link = word >> 24, word & 0xffffff
                if link & 0x800000:
                    link -= 0x1000000
                assert read(site+4, "<I") == 0x11223344
                assert kind in (100, 102)
                result.append((site, kind, offset))
            link = self.num()
        return result

    @staticmethod
    def fix(chain, addr):
        for site, kind, offset in chain:
            write(site, addr+offset if kind == 100 else read(addr+offset))

    def bind(self):
        kernel = modules["Kernel"]
        for chain, name in zip(self.alloc, ("NewRec", "NewArr")):
            self.fix(chain, kernel.code+kernel.named[name][1])
        for i, imp in enumerate(self.imports):
            kind = self.num()
            while kind:
                name, fp = self.name_at_pos(), self.num()
                if imp.startswith("$"):
                    assert imp == "$bbcp-kernel" and kind == 4
                    chain = self.chain()
                    self.fix(chain, foreign[name])
                    for site, k, off in chain:
                        assert k == 100 and off == 0
                        foreign_sites.append((site, name))
                else:
                    target = modules[imp]
                    ofp, off, ident, ref = target.named[name] if name else target.anon[fp]
                    assert ident & 15 == kind
                    if kind == 2:
                        opt = self.num()
                        assert (off if opt & 1 else ofp) == fp
                        self.fix(self.chain(), ref)
                    elif kind in (3, 4):
                        assert fp == ofp
                        self.fix(self.chain(), (target.vars if kind == 3 else target.code)+off)
                    else:
                        assert kind == 1 and fp == ofp
                kind = self.num()
            if not imp.startswith("$"):
                write(read(self.desc+136)+8*i, modules[imp].desc)
        assert self.pos == len(self.blob)
        print(f"{self.name}: {len(self.patched)} audited LP64 fixup sites")


paths = ["System/Code/Kernel.ocf", "Darwin/Code/PlatformHooks.ocf",
         "Darwin/Code/Platform.ocf", "Native/Code/Heap.ocf"]
if (root/"Std/Code/Loader.ocf").exists():
    paths += ["System/Code/Files.ocf", "Darwin/Code/BootFiles.ocf", "Std/Code/Loader.ocf"]
if len(sys.argv) > 4:
    paths = sys.argv[4:]
for i, path in enumerate(paths):
    m = Module(root/path, 0x100000000+0x400000*i)
    m.bind()
print("Bootstrap relocation audit passed (LP64 symbolic addresses)")

if len(sys.argv) >= 4:
    # Encode internal relocations explicitly. Foreign pointers are resolved at runtime.
    external = {site for site, _ in foreign_sites}
    internal = sorted(site for site in pointer_sites - external if read(site))
    # Runtime resolves foreign slots by name. Leave deterministic zero
    # placeholders rather than synthetic resolver tokens in the image.
    for site in external:
        write(site, 0)
    origin = 0x100000000
    def offset(addr):
        assert any(base <= addr <= base + len(data) for base, data in segments.items()), hex(addr)
        return addr-origin
    for site in internal:
        value = read(site)
        write(site, offset(value) if value else 0)
    dest = pathlib.Path(sys.argv[3])
    with dest.open("w") as f:
        def emit(line):
            print(line, file=f)
        for i, (base, data) in enumerate(segments.items()):
            emit(f"static const unsigned char seg{i}[] = {{")
            if not data:
                emit("0,")
            for j in range(0, len(data), 32):
                emit(",".join(str(x) for x in data[j:j+32])+",")
            emit("};")
        emit("static const struct segment segments[] = {")
        for i, (base, data) in enumerate(segments.items()):
            executable = int(any(m.code == base for m in modules.values()))
            emit(f"{{0x{base-origin:x}ULL, sizeof(seg{i}), seg{i}, {executable}}},")
        emit("};")
        emit("static const struct foreign_fix foreign_fixes[] = {")
        for site, name in foreign_sites:
            emit(f'{{0x{site-origin:x}ULL, "{name}"}},')
        emit("};")
        emit("static const uintptr_t internal_fixes[] = {")
        for site in internal:
            emit(f"0x{site-origin:x}ULL,")
        emit("};")
        emit(f"#define IMAGE_SIZE 0x{len(modules)*0x400000:x}ULL")
        for key, m in modules.items():
            emit(f"#define {key.upper()}_CODE (image_base + 0x{m.code-origin:x}ULL)")
            emit(f"#define {key.upper()}_DESC (image_base + 0x{m.desc-origin:x}ULL)")
        if "NativeHeap" in modules:
            h = modules["NativeHeap"]
            for name in ("Main", "Finalized"):
                emit(f"#define NATIVEHEAP_{name.upper()} (image_base + 0x{h.code+h.named[name][1]-origin:x}ULL)")
        k = modules["Kernel"]
        for name in ("bootInfo", "modList", "Collect", "UnloadMod", "ThisMod", "ThisObject", "GetLoaderResult"):
            _, off, kind, _ = k.named[name]
            addr = (k.code if kind & 15 == 4 else k.vars)+off
            emit(f"#define KERNEL_{name.upper()} (image_base + 0x{addr-origin:x}ULL)")
        emit("static const struct boot_module boot_modules[] = {")
        for key,m in modules.items():
            emit(f'{{0x{m.desc-origin:x}ULL, 0x{m.code-origin:x}ULL, "{key}"}},')
        emit("};")
