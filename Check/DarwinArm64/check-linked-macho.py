#!/usr/bin/env python3
"""Validate direct linked Mach-O and export a Linux execution witness.

Decode the emitted dyld streams independently. The generated header is
used only by the Linux test loader, never by the production Mach-O.
"""
import hashlib
import pathlib
import struct
import sys

blob = pathlib.Path(sys.argv[1]).read_bytes()
base = 0x100000000
assert struct.unpack_from("<8I", blob) == (0xfeedfacf, 0x100000c, 0, 2, 13, 832, 0x200085, 0)
segments = []
dylibs = []
commands = {}
p = 32
for _ in range(13):
    kind, size = struct.unpack_from("<II", blob, p)
    assert size >= 8 and size % 8 == 0
    if kind == 0x19:
        name, addr, vsize, off, fsize, maxprot, prot, sections, flags = struct.unpack_from("<16s4Q4I", blob, p+8)
        assert maxprot == prot and off+fsize <= len(blob)
        segments.append((name.rstrip(b"\0"), addr, vsize, off, fsize, prot))
    elif kind == 0xc:
        nameoff, = struct.unpack_from("<I", blob, p+8)
        dylibs.append(blob[p+nameoff:p+size].split(b"\0")[0])
    else:
        assert kind not in commands
        commands[kind] = p
    p += size
assert p == 32+832
assert [s[0] for s in segments] == [b"__PAGEZERO", b"__TEXT", b"__DATA", b"__LINKEDIT"]
assert dylibs == [b"/usr/lib/libSystem.B.dylib", b"@loader_path/libbbcp-kernel.dylib"]
_, _, textsize, _, _, prot = segments[1]
assert prot == 5
_, dataaddr, datasize, dataoff, datasize_file, prot = segments[2]
assert (dataaddr, dataoff, datasize_file, prot) == (base+textsize, textsize, datasize, 3)
assert textsize % 0x4000 == datasize % 0x4000 == 0
_, linkaddr, linksize, linkoff, linkbytes, prot = segments[3]
assert (linkaddr, linkoff, prot) == (base+dataoff+datasize, dataoff+datasize, 1)
assert linkoff+linkbytes == len(blob)
entry, stack = struct.unpack_from("<QQ", blob, commands[0x80000028]+8)
assert entry == 0x1000 and stack == 0
ro, rs, bo, bs, *unused = struct.unpack_from("<10I", blob, commands[0x80000022]+8)
assert ro == linkoff and bo == ro+rs and not any(unused)

def uleb(stream, p):
    value = 0
    for shift in range(0, 35, 7):
        b = stream[p]; p += 1
        value |= (b & 127) << shift
        if not b & 128:
            return value, p
    raise AssertionError("overlong ULEB")

reb = blob[ro:ro+rs]
bind = blob[bo:bo+bs]
assert reb[0] == 0x11 and reb[-1] == bind[-1] == 0
p = 1
internal = {}
while p < len(reb)-1:
    assert reb[p] == 0x22
    off, p = uleb(reb, p+1)
    assert reb[p] == 0x51 and off+8 <= datasize; p += 1
    site = dataoff+off
    assert site not in internal
    value, = struct.unpack_from("<Q", blob, site)
    assert base <= value <= base+linkoff
    internal[site] = value-base
p = 0
foreign = {}
while p < len(bind)-1:
    assert bind[p:p+3] == b"\x12\x40_"
    end = bind.index(0, p+3)
    name = bind[p+3:end].decode("ascii")
    assert name.startswith("bbcp_") and bind[end+1:end+3] == b"\x51\x72"
    off, p = uleb(bind, end+3)
    assert bind[p] == 0x90 and off+8 <= datasize; p += 1
    site = dataoff+off
    assert site not in internal and site not in foreign
    assert blob[site:site+8] == bytes(8)
    foreign[site] = name
assert internal and foreign
sigoff, sigsize = struct.unpack_from("<II", blob, commands[0x1d]+8)
assert sigoff+sigsize == len(blob)
assert struct.unpack_from(">6I", blob, sigoff) == (0xfade0cc0, sigsize, 1, 0, 24, 0)
cd = blob[sigoff+24:]
assert struct.unpack_from(">9I", cd) == (0xfade0c02, len(cd), 0x20400, 0x20002, 104, 88, 0, (sigoff+4095)//4096, sigoff)
assert struct.unpack_from(">3Q", cd, 64) == (0, textsize, 1)
for i in range((sigoff+4095)//4096):
    assert cd[104+i*32:136+i*32] == hashlib.sha256(blob[i*4096:min(sigoff,(i+1)*4096)]).digest()
print(f"Linked Mach-O: {len(internal)} rebases, {len(foreign)} bindings, all signature hashes verified")
if len(sys.argv) > 2:
    # bbcp_boot_image expects relative values. Convert only the audited
    # rebases; all executable bytes remain exactly as emitted.
    data = bytearray(blob[:linkoff])
    for site, target in internal.items():
        struct.pack_into("<Q", data, site, target)
    out = pathlib.Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    (out/"mapped.bin").write_bytes(data)
    with (out/"fixups.h").open("w") as f:
        print(f"#define TEXT_SIZE {textsize}\n#define IMAGE_SIZE {linkoff}\n#define ENTRY {entry}", file=f)
        print("static const uintptr_t internal[] = {", file=f)
        for site in internal: print(f"{site},", file=f)
        print("};\nstatic const struct foreign_fix foreign[] = {", file=f)
        for site, name in foreign.items(): print(f'{{{site}, "{name}"}},', file=f)
        print("};", file=f)
