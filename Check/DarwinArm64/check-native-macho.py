"""Independently audit CP-produced Mach-O headers, signature and ARM64 code."""
import hashlib
import pathlib
import struct
import sys

from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM
from unicorn import arm64_const as reg

root = pathlib.Path(sys.argv[1])

def audit(path):
    blob = path.read_bytes()
    magic, cpu, subtype, filetype, ncmd, cmds, flags, reserved = struct.unpack_from("<8I", blob)
    assert (magic, cpu, subtype, filetype, flags, reserved) == (0xfeedfacf, 0x100000c, 0, 2, 0x200085, 0)
    assert (ncmd, cmds) == (11, 600)
    pos = 32
    commands, segments = {}, {}
    for _ in range(ncmd):
        kind, size = struct.unpack_from("<II", blob, pos)
        assert size >= 8 and size % 8 == 0 and pos + size <= 32 + cmds
        cmd = blob[pos:pos + size]
        if kind == 0x19:
            name, address, vsize, off, fsize, maxprot, initprot, nsections, _ = struct.unpack_from("<16s4Q4I", cmd, 8)
            name = name.rstrip(b"\0")
            assert name not in segments and maxprot == initprot
            assert off + fsize <= len(blob) and fsize <= vsize
            segments[name] = address, vsize, off, fsize, initprot
            if name == b"__TEXT":
                assert nsections == 1 and size == 152
                section, segname, sectionaddr, codesize, codeoff, align, reloff, nreloc, attrs, *rest = struct.unpack_from("<16s16s2Q8I", cmd, 72)
                assert section.rstrip(b"\0") == b"__text" and segname.rstrip(b"\0") == name
                assert sectionaddr == address + codeoff and codeoff >= 32 + cmds
                assert codeoff + codesize <= fsize and codesize % 4 == 0
                assert (align, reloff, nreloc, attrs) == (2, 0, 0, 0x80000400)
            else:
                assert nsections == 0 and size == 72
        else:
            assert kind not in commands
            commands[kind] = cmd
        pos += size
    assert pos == 32 + cmds
    address, textsize, off, fsize, prot = segments[b"__TEXT"]
    assert (address, off, fsize, prot) == (0x100000000, 0, textsize, 5) and textsize % 0x4000 == 0
    assert segments[b"__PAGEZERO"] == (0, address, 0, 0, 0)
    linkaddr, linksize, linkoff, linkbytes, prot = segments[b"__LINKEDIT"]
    assert (linkaddr, linkoff, linkbytes, prot) == (address + textsize, textsize, linksize, 1)
    assert linkoff + linkbytes == len(blob)
    assert set(commands) == {0x80000022, 2, 0xb, 0xe, 0x32, 0x80000028, 0xc, 0x1d}
    assert commands[0x80000022][8:] == bytes(40)
    assert commands[0xe][12:].split(b"\0")[0] == b"/usr/lib/dyld"
    assert commands[0xc][24:].split(b"\0")[0] == b"/usr/lib/libSystem.B.dylib"
    assert struct.unpack_from("<4I", commands[0x32], 8) == (1, 0xb0000, 0xb0000, 0)
    entry, stack = struct.unpack_from("<QQ", commands[0x80000028], 8)
    assert (entry, stack) == (codeoff, 0)
    symoff, nsyms, stroff, strsize = struct.unpack_from("<4I", commands[2], 8)
    assert (symoff, nsyms, stroff, strsize) == (linkoff, 1, linkoff + 16, 16)
    assert struct.unpack_from("<IBBHQ", blob, symoff) == (1, 0xf, 1, 0, address + entry)
    assert blob[stroff:stroff+7] == b"\0_main\0"
    sigoff, sigsize = struct.unpack_from("<II", commands[0x1d], 8)
    assert sigoff == stroff + strsize and sigoff + sigsize == len(blob)
    signature = blob[sigoff:]
    assert struct.unpack_from(">6I", signature) == (0xfade0cc0, sigsize, 1, 0, 24, 0)
    cd = signature[24:]
    cmagic, cdsize, version, cflags, hashes, ident, special, slots, limit = struct.unpack_from(">9I", cd)
    assert (cmagic, cdsize, version, cflags) == (0xfade0c02, len(cd), 0x20400, 0x20002)
    assert (hashes, ident, special, limit) == (104, 88, 0, sigoff)
    assert cd[36:40] == bytes([32, 2, 0, 12])
    assert cd[40:64] == bytes(24)
    assert struct.unpack_from(">3Q", cd, 64) == (0, textsize, 1)
    assert cd[ident:hashes].rstrip(b"\0") == b"org.bbcp.arm64"
    assert slots == (sigoff + 4095) // 4096 and len(cd) == hashes + slots * 32
    for i in range(slots):
        expected = hashlib.sha256(blob[i*4096:min(sigoff,(i+1)*4096)]).digest()
        assert cd[hashes+i*32:hashes+(i+1)*32] == expected, (path, i)
    # Map the actual __TEXT contents at two independent slides. The OS loader
    # is not simulated: enter at LC_MAIN with the AAPCS64 call contract.
    for slide in (0, 0x2000000):
        addr = address + slide
        uc = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
        uc.mem_map(addr, textsize)
        uc.mem_write(addr, blob[:textsize])
        uc.mem_map(0x200000, 0x100000)
        sp, ret = 0x2ff000, addr + textsize
        uc.reg_write(reg.UC_ARM64_REG_SP, sp)
        uc.reg_write(reg.UC_ARM64_REG_LR, ret)
        for i in range(19, 29):
            uc.reg_write(getattr(reg, f"UC_ARM64_REG_X{i}"), 0x123400 + i)
        uc.emu_start(addr + entry, ret, count=1000000)
        assert uc.reg_read(reg.UC_ARM64_REG_PC) == ret
        assert uc.reg_read(reg.UC_ARM64_REG_X0) == 37
        assert uc.reg_read(reg.UC_ARM64_REG_SP) == sp
        for i in range(19, 29):
            assert uc.reg_read(getattr(reg, f"UC_ARM64_REG_X{i}")) == 0x123400 + i
    print(f"{path.name}: valid ARM64 PIE layout, {slots} verified SHA-256 signature slots, Main=37 at two slides")

for name in ("DirectSmoke", "DirectCompound", "DirectStrings"):
    audit(root / (name + ".macho"))
