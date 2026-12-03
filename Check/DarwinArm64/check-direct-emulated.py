"""Execute CP-emitted instruction words; assert result, ABI and trap immediate."""
import pathlib
import struct
import sys

from unicorn import Uc, UcError, UC_ARCH_ARM64, UC_MODE_ARM
from unicorn.arm64_const import (UC_ARM64_REG_SP, UC_ARM64_REG_LR,
                                 UC_ARM64_REG_PC, UC_ARM64_REG_X0,
                                 UC_ARM64_REG_X28)

root = pathlib.Path(sys.argv[1])
for name, expected, trap in [
    ("DirectSmoke", 37, None), ("DirectCompound", 37, None),
    ("Bounds", None, 135), ("NilRecord", None, 203),
]:
    code = (root / (name + ".bin")).read_bytes()
    uc = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
    uc.mem_map(0x100000, 0x100000)
    uc.mem_map(0x200000, 0x100000)
    uc.mem_write(0x100000, code)
    uc.reg_write(UC_ARM64_REG_SP, 0x2FF000)
    uc.reg_write(UC_ARM64_REG_LR, 0x1FF000)
    uc.reg_write(UC_ARM64_REG_X28, 0x987654)
    try:
        uc.emu_start(0x100000, 0x1FF000, count=1000000)
    except UcError:
        assert trap is not None, name
        pc = uc.reg_read(UC_ARM64_REG_PC)
        word, = struct.unpack("<I", uc.mem_read(pc, 4))
        assert word & 0xFFE0001F == 0xD4200000, (name, hex(word))
        assert (word >> 5) & 0xFFFF == trap, (name, hex(word))
        print(f"{name}: BRK {trap}")
    else:
        assert trap is None, name
        assert uc.reg_read(UC_ARM64_REG_PC) == 0x1FF000, name
        assert uc.reg_read(UC_ARM64_REG_X0) == expected, name
        assert uc.reg_read(UC_ARM64_REG_SP) == 0x2FF000, name
        assert uc.reg_read(UC_ARM64_REG_X28) == 0x987654, name
        print(f"{name}: {expected}; SP and x28 preserved")
