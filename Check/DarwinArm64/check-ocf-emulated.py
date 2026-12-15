"""Independent test reader for original 64-bit OCF fixup chains.

This is a test, not a production loader or an implementation of Kernel's GC.
Allocation entry points are instrumented ABI probes returning fixture addresses.
"""
import pathlib
import struct
import sys

from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm64_const import (
    UC_ARM64_REG_SP, UC_ARM64_REG_LR, UC_ARM64_REG_PC,
    UC_ARM64_REG_X0, UC_ARM64_REG_X1, UC_ARM64_REG_X2, UC_ARM64_REG_X28,
)

root = pathlib.Path(sys.argv[1])
uc = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
uc.mem_map(0x100000, 0x100000)
uc.mem_map(0x300000, 0x100000)
STOP, SP = 0x100000, 0x1ff000
NEWREC, NEWARR = 0x300000, 0x300004
uc.mem_write(NEWREC, struct.pack("<II", 0xd65f03c0, 0xd65f03c0))
modules = {}
# External addresses deliberately exceed 4GB, unlike the normal fixtures.
FOREIGN = 0x120000000
uc.mem_map(FOREIGN, 0x10000)
uc.mem_write(FOREIGN, (root / "foreign.bin").read_bytes())
foreign_targets = {
    "$libm": {"sqrt": FOREIGN, "frexp": FOREIGN+64},
    "$bbcp-test": {"mix": FOREIGN+128, "floats": FOREIGN+192,
                   "identity": FOREIGN+256, "negative_byte": FOREIGN+320},
}


def get(addr, fmt="<Q"):
    return struct.unpack(fmt, uc.mem_read(addr, struct.calcsize(fmt)))[0]


def put(addr, value, fmt="<Q"):
    uc.mem_write(addr, struct.pack(fmt, value))


def string(addr):
    result = bytearray()
    for i in range(256):
        v = get(addr + i, "<B")
        if not v:
            return result.decode()
        result.append(v)
    raise AssertionError("unterminated name")


class Module:
    def __init__(self, file, base):
        self.blob = file.read_bytes()
        magic, proc, hs, ms, ds, cs, vs = struct.unpack_from("<7I", self.blob)
        assert (magic, proc) == (0x6f4f4346, 13)
        assert hs >= 32 and hs % 16 == 0 and cs % 4 == 0
        assert max(ms, ds, cs, vs) < 0x10000
        assert hs + ms + ds + cs < len(self.blob)
        self.pos = 28
        count = self.num()
        self.name = self.name_at_pos()
        imports = [self.name_at_pos() for _ in range(count)]
        assert self.pos <= hs
        uc.mem_map(base, 0x40000)
        self.meta, self.desc, self.code, self.vars = [base + 0x10000*i for i in range(4)]
        self.ms, self.ds, self.cs = ms, ds, cs
        self.pos = hs
        for dest, size in [(self.meta, ms), (self.desc, ds), (self.code, cs)]:
            if size:
                uc.mem_write(dest, self.blob[self.pos:self.pos+size])
            self.pos += size
        self.patched = set()
        for addr in (NEWREC, NEWARR, self.meta, self.desc, self.code, self.vars):
            self.fix(addr)
        assert get(self.desc+80) == self.code
        assert get(self.desc+88) == self.vars
        assert get(self.desc+104) == self.code
        assert get(self.desc+112) == self.vars
        assert get(self.desc+64, "<I") == cs
        assert get(self.desc+68, "<I") == vs
        assert get(self.desc+56, "<I") == count
        assert string(self.desc+152) == self.name
        for i, imp in enumerate(imports):
            if imp.startswith("$"):
                symbols = foreign_targets[imp]
                kind = self.num()
                while kind:
                    assert kind == 4
                    name, fp = self.name_at_pos(), self.num()
                    self.fix(symbols[name])
                    kind = self.num()
                assert get(get(self.desc+136)+8*i) == 0
                continue
            target = modules[imp]
            kind = self.num()
            while kind:
                name, fp = self.name_at_pos(), self.num()
                obj = target.symbols[name] if name else target.anonymous[fp]
                ofp, off, ident, ref = obj
                assert ident & 15 == kind, (name, kind, obj)
                if kind == 2:
                    opt = self.num()
                    assert (off if opt & 1 else ofp) == fp
                    self.fix(ref)
                elif kind == 3:
                    assert ofp == fp
                    self.fix(target.vars + off)
                elif kind == 4:
                    assert ofp == fp
                    self.fix(target.code + off)
                else:
                    assert kind == 1 and ofp == fp
                kind = self.num()
            put(get(self.desc+136)+8*i, target.desc)
        assert self.pos == len(self.blob), (self.name, self.pos, len(self.blob))
        names = get(self.desc+120)
        exports = get(self.desc+144)
        self.symbols, self.anonymous = {}, {}
        n = get(exports, "<I")
        assert n < 1000
        for i in range(n):
            fp, off, ident, pad, ref = struct.unpack("<iiiIQ", uc.mem_read(exports+4+24*i, 24))
            name = string(names + (ident >> 8))
            obj = fp, off, ident, ref
            if name:
                self.symbols[name] = obj
            else:
                self.anonymous[off] = obj
        modules[self.name] = self

    def num(self):
        val, shift = 0, 0
        for _ in range(5):
            b = self.blob[self.pos]
            self.pos += 1
            val |= (b & 127) << shift
            shift += 7
            if not b & 128:
                return val - (1 << shift) if b & 64 else val
        raise AssertionError("bad signed number")

    def name_at_pos(self):
        end = self.blob.index(0, self.pos)
        name = self.blob[self.pos:end].decode()
        self.pos = end + 1
        return name

    def fix(self, addr):
        link = self.num()
        while link:
            offset = self.num()
            while link:
                if link > 0:
                    assert link + 8 <= self.cs and link % 8 == 0
                    site = self.code + link
                elif -link < self.ms:
                    assert -link + 8 <= self.ms
                    site = self.meta - link
                else:
                    assert -link - self.ms + 8 <= self.ds
                    site = self.desc - link - self.ms
                assert site not in self.patched, (self.name, link)
                self.patched.add(site)
                word = get(site, "<I")
                kind, nxt = word >> 24, word & 0xffffff
                if nxt & 0x800000:
                    nxt -= 0x1000000
                assert get(site+4, "<I") == 0x11223344
                if kind == 100:
                    put(site, addr+offset)
                elif kind == 102:
                    put(site, get(addr+offset))
                else:
                    raise AssertionError(("unexpected fixup", kind))
                link = nxt
            link = self.num()

    def call(self, name=None):
        addr = self.code if name is None else self.code + self.symbols[name][1]
        return execute(addr)


def execute(addr):
    uc.reg_write(UC_ARM64_REG_SP, SP)
    uc.reg_write(UC_ARM64_REG_LR, STOP)
    uc.reg_write(UC_ARM64_REG_X28, 0x12345)
    uc.emu_start(addr, STOP, count=1000000)
    assert uc.reg_read(UC_ARM64_REG_PC) == STOP
    assert uc.reg_read(UC_ARM64_REG_SP) == SP
    assert uc.reg_read(UC_ARM64_REG_X28) == 0x12345
    return uc.reg_read(UC_ARM64_REG_X0)


def module(sub, tail, base):
    return Module(root/sub/"Code"/(tail+".ocf"), base)


one = module("Native", "One", 0x10000000)
two = module("Native", "Two", 0x30000000)
assert get(two.symbols["D"][3]+24) == one.symbols["R"][3]
assert get(two.symbols["D"][3]+32) == two.symbols["D"][3]
sig = one.symbols["Add"][3]
assert get(sig) == 6 and get(sig+8, "<I") == 1
assert get(sig+12, "<I") & 15 == 10 and get(sig+16) == 6
one.call()
two.call()
assert two.call("Main") == 37
assert get(one.vars+one.symbols["n"][1], "<I") == 35
execute(get(one.desc+48))
assert get(one.vars+one.symbols["n"][1], "<I") == 0
print("NativeOne/Two: cross-module procedure, record variable, inherited type, signature, BEGIN/CLOSE and fingerprints OK")

types = module("Native", "Types", 0x50000000)
d = types.symbols["Derived"][3]
b = types.symbols["Base"][3]
assert get(d, "<i") == 24
assert get(d+8) == types.desc and get(b+8) == types.desc
assert get(d+24) == b and get(d+32) == d
assert get(d-8) == 0 and get(d-16) == (1<<64)-1
assert get(d+160, "<i") == 8 and get(d+164, "<i") == -8 and get(d+168, "<i") == -1
assert get(types.desc+60, "<i") == 4
ptrmap = get(types.desc+128)
assert sorted(get(ptrmap+i*4, "<i") for i in range(4)) == sorted([types.symbols[n][1] for n in ("a", "f", "p")] + [24])
print("NativeTypes: original Kernel.Type and Module pointer map verified")

# Only verify the calls and the generated code's use of the canonical layouts.
# These fixed addresses are test fixtures, not a heap/GC implementation.
calls = []
return_nil = True
def probe(uc, addr, size, data):
    if addr == NEWREC:
        assert uc.reg_read(UC_ARM64_REG_X0) == d
        if calls:
            # This procedure cleared the global p before NEW.  A strict
            # stack scan must still see the exact record start while the
            # caller retains only a field designator.
            assert calls == ["rec"]
            assert get(types.vars+types.symbols["p"][1]) == 0
            sp = uc.reg_read(UC_ARM64_REG_SP)
            words = struct.unpack("<" + "Q"*((SP-sp)//8), uc.mem_read(sp, SP-sp))
            assert 0x310010 in words, "exact record owner missing from stack"
            ptr = 0x340010
        else:
            ptr = 0x310010
        calls.append("rec")
        put(ptr-8, d)
    else:
        args = tuple(uc.reg_read(r) for r in (UC_ARM64_REG_X0, UC_ARM64_REG_X1, UC_ARM64_REG_X2))
        assert args in ((4, 3, 1), (4, 3, 0)), args
        calls.append(args)
        ptr = 0x320010 if args[2] else 0x330010
    uc.reg_write(UC_ARM64_REG_X0, 0 if return_nil else ptr)
allocation_hook = uc.hook_add(UC_HOOK_CODE, probe, begin=NEWREC, end=NEWARR)
types.call()
assert types.call("Main") == 0
assert calls == ["rec", (4, 3, 1), (4, 3, 0)], calls
return_nil = False
calls.clear()
assert types.call("Main") == 37
assert get(0x320010+24, "<I") == 3
assert get(0x320010+28+4, "<I") == 4
assert get(0x330010+24+8, "<I") == 3
assert calls == ["rec", (4, 3, 1), (4, 3, 0)]
guards = module("Native", "Guards", 0x60000000)
guards.call()
# base and derived each contain one imported private pointer, plus p.
assert get(guards.desc+60, "<i") == 3
guard_map = get(guards.desc+128)
assert len({get(guard_map+i*4, "<i") for i in range(3)}) == 3
assert guards.call("Good") == 37
assert guards.call("PointerGood") == 37
assert guards.call("PointerIs") == 1
# GC mark bits are not part of the descriptor address.
put(0x310010-8, d | 1)
assert guards.call("PointerIs") == 1
put(0x310010-8, d)

# A failing guard must execute the canonical type-check BRK, not a load
# from an invalid address, a fall-through, or an assertion in the fixture.
def expect_trap(name, number, target=guards):
    observed = []
    def trap(uc, addr, size, data):
        word = get(addr, "<I")
        if word & 0xffe0001f == 0xd4200000:
            observed.append((word >> 5) & 0xffff)
            uc.emu_stop()
    hook = uc.hook_add(UC_HOOK_CODE, trap)
    try:
        try:
            target.call(name)
        except AssertionError:
            pass
        assert observed == [number], (name, observed)
    finally:
        uc.hook_del(hook)

expect_trap("Bad", 132)
# Replace the heap fixture's descriptor with the base descriptor, not a
# different heap representation. This makes the pointer guard fail.
put(0x310010-8, b)
assert guards.call("PointerIs") == 0
expect_trap("PointerBad", 132)
put(0x310010-8, d)
print("NativeGuards: imported private pointer fields, dynamic pointer/record guards, IS and trap 132 OK")
calls.clear()
assert types.call("Root") == 37
assert calls == ["rec", "rec"]
assert get(0x310010+16,"<I") == 31
uc.hook_del(allocation_hook)
print("NativeTypes: tagged VAR forwarding, IS, NEW call ABI, NIL returns, array layout and exact root retention OK (ABI probes only)")

methods = module("Native", "Methods", 0x72000000)
overrides = module("Native", "Overrides", 0x74000000)
methods.call()
overrides.call()
md = methods.symbols["Base"][3]
od = overrides.symbols["Derived"][3]
assert get(od+24) == md and get(od+32) == od
assert methods.code <= get(md-8) < methods.code + methods.cs
assert get(md-8) == get(od-8)  # inherited FINALIZE
slots = [i for i in range(1, 5) if get(md-8*(i+1)) != get(od-8*(i+1))]
assert len(slots) == 2
assert overrides.call("Main") == 37
put(0x350010-8, od)
put(overrides.vars+overrides.symbols["p"][1], 0x350010)
assert overrides.call("PointerMain") == 37
# Invoke the inherited FINALIZE slot with the original Kernel argument ABI.
uc.reg_write(UC_ARM64_REG_X0, 0x350010)
execute(get(od-8))
assert get(0x350010, "<i") == 37
put(0x350010, 15, "<i")
def check_receiver_root(uc, addr, size, data):
    sp = uc.reg_read(UC_ARM64_REG_SP)
    words = struct.unpack("<" + "Q"*((SP-sp)//8), uc.mem_read(sp, SP-sp))
    assert 0x350010 in words, "method receiver was not spilled as a root"
clear = overrides.code+overrides.symbols["Clear"][1]
hook = uc.hook_add(UC_HOOK_CODE, check_receiver_root, begin=clear, end=clear)
try:
    assert overrides.call("Root") == 37
finally:
    uc.hook_del(hook)
assert get(overrides.vars+overrides.symbols["p"][1]) == 0
expect_trap("NilCall", 203, overrides)
print("NativeMethods/Overrides: canonical method slots, imported inherited methods, dynamic VAR/pointer and superclass dispatch OK")

callbacks = module("Native", "Callbacks", 0x76000000)
indirect = module("Native", "Indirect", 0x78000000)
callbacks.call()
indirect.call()
assert get(callbacks.vars+callbacks.symbols["callback"][1]) == callbacks.code+callbacks.symbols["Add"][1]
assert get(callbacks.desc+60, "<i") == 0  # procedure code addresses are not heap roots
assert indirect.call("Main") == 37
expect_trap("BadCall", 203, indirect)
assert indirect.call("WithMain") == 37
put(indirect.vars+indirect.symbols["p"][1], 0x360010)
put(0x360010-8, d)
put(0x360010+16, 37, "<i")
assert indirect.call("WithPointer") == 37
assert indirect.call("Choice") == 37
put(0x360010-8, b)
assert indirect.call("WithPointer") == 0
assert indirect.call("Choice") == 0
indirect.call("EmptyElse")
expect_trap("BadWith", 129, indirect)
print("NativeCallbacks/Indirect: procedure relocation, callbacks, indirect calls, WITH/default and traps OK")

system = module("Native", "System", 0x7a000000)
system.call()
assert system.call("Main") == 37
print("NativeSystem: ADR of globals, fields, procedures and descriptors; scalar GET/PUT OK")

primitives = module("Native", "Primitives", 0x7c000000)
primitives.call()
assert primitives.call("Main") == 37
small_calls = []
def small_probe(uc, addr, size, data):
    args = tuple(uc.reg_read(r) for r in (UC_ARM64_REG_X0,UC_ARM64_REG_X1,UC_ARM64_REG_X2))
    small_calls.append(args)
    ptr = 0x370010+0x1000*(len(small_calls)-1)
    uc.reg_write(UC_ARM64_REG_X0,ptr)
hook = uc.hook_add(UC_HOOK_CODE,small_probe,begin=NEWARR,end=NEWARR)
try:
    assert primitives.call("NewSmall") == 37
finally:
    uc.hook_del(hook)
assert small_calls == [(3,2,0),(2,2,1),(1,2,0),(9,2,1),(6,2,0),(11,2,0)]
expect_trap("Narrow", 134, primitives)
expect_trap("BadIncl", 134, primitives)
expect_trap("BadShift", 134, primitives)
expect_trap("Overflow", 138, primitives)
expect_trap("BadAbs", 138, primitives)
print("NativePrimitives: narrow scalars, signed/unsigned calls, sets, shifts and range/overflow traps OK")

arrays = module("Native", "Arrays", 0x7e000000)
arrays.call()
item = arrays.symbols["Item"][3]
array_calls = []
nil_arrays = True
def array_probe(uc, addr, size, data):
    args = tuple(uc.reg_read(r) for r in (UC_ARM64_REG_X0,UC_ARM64_REG_X1,UC_ARM64_REG_X2))
    array_calls.append(args)
    ptr = 0x380010+0x1000*(len(array_calls)-1)
    uc.reg_write(UC_ARM64_REG_X0,0 if nil_arrays else ptr)
hook = uc.hook_add(UC_HOOK_CODE,array_probe,begin=NEWARR,end=NEWARR)
try:
    assert arrays.call("Main") == 0
    assert array_calls == [(4,6,2),(4,6,0),(4,6,1),(item,6,2)]
    nil_arrays = False
    array_calls.clear()
    assert arrays.call("Main") == 37
    assert array_calls == [(4,6,2),(4,6,0),(4,6,1),(item,6,2)]
    assert get(0x380010+24,"<I") == 3 and get(0x380010+28,"<I") == 2
    assert get(0x380010+32+5*4,"<I") == 7
    assert get(0x381010+24+5*4,"<I") == 37
    assert get(0x382010+24,"<I") == 2 and get(0x382010+28+5*4,"<I") == 37
    assert get(0x383010+32+5*get(item,"<I"),"<I") == 37
    expect_trap("InnerBounds",135,arrays)
    expect_trap("OuterBounds",135,arrays)
    expect_trap("BadSize",138,arrays)
    assert len(array_calls) == 4
finally:
    uc.hook_del(hook)
assert get(item+160,"<i") == 8
def check_array_root(uc, addr, size, data):
    sp = uc.reg_read(UC_ARM64_REG_SP)
    words = struct.unpack("<"+"Q"*((SP-sp)//8),uc.mem_read(sp,SP-sp))
    assert 0x380010 in words
clear = arrays.code+arrays.symbols["Clear"][1]
hook = uc.hook_add(UC_HOOK_CODE,check_array_root,begin=clear,end=clear)
try:
    assert arrays.call("Root") == 7
finally:
    uc.hook_del(hook)
assert get(arrays.vars+arrays.symbols["a"][1]) == 0
print("NativeArrays: original multidimensional headers, fixed/dynamic/record arrays, slices, open views, roots and traps OK (ABI probes only)")
cases = module("Native","Case",0x80000000)
cases.call()
assert cases.call("Main") == 37
expect_trap("Bad",130,cases)
print("NativeCase: ranges, alternatives, selector evaluation, EXIT, ELSE and trap 130 OK")

memory = module("Native", "KernelMemory", 0x82000000)
memory.call()
assert memory.call("Main") == 37
assert get(memory.desc+60,"<i") == 0  # raw pointers are not managed roots
high_block, high_desc = 0x100001000, 0x100002000
uc.mem_map(0x100000000,0x10000)
put(high_desc,25,"<i")
uc.reg_write(UC_ARM64_REG_X0,high_block)
uc.reg_write(UC_ARM64_REG_X1,high_desc)
assert memory.call("High") == high_block+48
expect_trap("NilRaw",203,memory)
print("NativeKernelMemory: original portable Next, raw records/arrays, untagged VAR and >4 GB addresses OK")

hooks = module("Native","KernelHooks",0x84000000)
hooks.call()
assert hooks.call("Main") == 37
expect_trap("FailScan",20,hooks)
print("NativeKernelHooks: original Call/MarkLocals/FPU hook paths and stack-register queries OK (mock platform callbacks)")

strings = module("Direct","Strings",0x86000000)
strings.call()
assert strings.call("Main") == 37
print("DirectStrings OCF: relocated globals and position-independent string data OK")

foreign = module("Native","Foreign",0x88000000)
foreign.call()
assert foreign.call("Main") == 37
print("NativeForeign: $library aliases, >4GB targets, VAR, integer/FP register and Darwin stack arguments, narrow return OK")

# Negative checks of this independent reader, not of a running native StdLoader.
from tempfile import TemporaryDirectory
with TemporaryDirectory() as temp:
    wrong_target = pathlib.Path(temp)/"wrong.ocf"
    blob = bytearray((root/"Native/Code/One.ocf").read_bytes())
    struct.pack_into("<I", blob, 4, 12)
    wrong_target.write_bytes(blob)
    try:
        Module(wrong_target, 0x70000000)
    except AssertionError:
        pass
    else:
        raise AssertionError("AMD64 target accepted")
old = one.symbols["Add"]
one.symbols["Add"] = (old[0]^1, *old[1:])
try:
    Module(root/"Native/Code/Two.ocf", 0x71000000)
except AssertionError:
    pass
else:
    raise AssertionError("wrong imported fingerprint accepted")
finally:
    one.symbols["Add"] = old
print("Independent OCF reader: AMD64 target and incompatible import fingerprint rejected")

# Optional fixture for the native libffi bridge: the actual emitted Read
# procedure and its local Sum helper have no external address dependencies.
# The test copies the code into RX memory on real/emulated AArch64, and
# rebases the two resident array descriptors and packed signature.
import os
fixture = os.environ.get("BBCP_NATIVE_REFLECT_FIXTURE")
if fixture:
    _, entry, _, sig = arrays.symbols["Read"]
    assert get(sig) == 6 and get(sig+8,"<I") == 1
    assert get(sig+12,"<I") & 15 == 11
    outer = get(sig+16)
    inner = get(outer+24)
    assert get(outer,"<I") == get(inner,"<I") == 0
    assert (get(outer+16,"<I") >> 4) & 15 == 2
    assert (get(inner+16,"<I") >> 4) & 15 == 1
    assert get(inner+24) == 6
    def c_array(name, address, length):
        data = uc.mem_read(address, length)
        return "static unsigned char "+name+"[] = {\n"+",\n".join(
            ",".join(str(b) for b in data[i:i+24]) for i in range(0,length,24)
        )+"\n};\n"
    pathlib.Path(fixture).write_text(
        "#define REFLECT_ENTRY "+str(entry)+"\n"+
        c_array("reflect_code",arrays.code,arrays.cs)+
        c_array("reflect_signature",sig,24)+
        c_array("reflect_outer",outer,32)+
        c_array("reflect_inner",inner,32))

# Optional real AArch64 Linux execution of the exact code calling libm.
# Only the Darwin-specific stack overflow cases use assembly witnesses.
fixture = os.environ.get("BBCP_NATIVE_FOREIGN_FIXTURE")
if fixture:
    _, entry, _, _ = foreign.symbols["MathOnly"]
    data = uc.mem_read(foreign.code, foreign.cs)
    parts = ["#define FOREIGN_ENTRY "+str(entry)+"\n",
             "#define FOREIGN_VAR_BYTES "+str(get(foreign.desc+68,"<I"))+"\n",
             "static unsigned char foreign_code[] = {\n"+",".join(map(str,data))+"};\n"]
    for site in sorted(foreign.patched):
        if foreign.code <= site < foreign.code+foreign.cs:
            target = get(site)
            offset = site-foreign.code
            if target == FOREIGN:
                parts.append(f"FIX({offset}, sqrt_fn);\n")
            elif target == FOREIGN+64:
                parts.append(f"FIX({offset}, frexp_fn);\n")
            elif foreign.vars <= target < foreign.vars+get(foreign.desc+68,"<I"):
                parts.append(f"FIX({offset}, variables+{target-foreign.vars});\n")
            else:
                # These sites belong to functions not executed by this test.
                assert target in foreign_targets["$bbcp-test"].values(), hex(target)
    pathlib.Path(fixture).write_text("#ifndef FIX\n"+"".join(parts[:3])+
        "#else\n"+"".join(parts[3:])+"#endif\n")
