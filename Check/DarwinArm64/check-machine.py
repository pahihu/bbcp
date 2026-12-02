#!/usr/bin/env python3
"""Verify independently assembled instructions and execute CP-generated words."""
import os
import pathlib
import resource
import signal
import struct
import subprocess
import sys

clang = os.environ.get("CLANG", "clang")
objcopy = os.environ.get("LLVM_OBJCOPY", "llvm-objcopy")
qemu = os.environ.get("QEMU_AARCH64", "qemu-aarch64")
resource.setrlimit(resource.RLIMIT_CORE, (0, 0))


def run(*args):
    subprocess.run(args, check=True)


sections = {}
name = None
for line in pathlib.Path(sys.argv[2]).read_text().splitlines():
    if line.startswith("BEGIN "):
        name = line[6:]
        assert name not in sections
        sections[name] = []
    elif line.startswith("W "):
        assert name is not None
        sections[name].append(int(line[2:]) & 0xffffffff)
    elif line == "END":
        name = None

expected = {"encodings", "execute", "abicalls", "overflow", "divzero",
            "muloverflow", "divoverflow", "bounds", "narrow", "advanced", "aggregate", "fpnan", "fpoverflow", "fpresize"}
assert set(sections) == expected and all(sections.values())
for name, words in sections.items():
    pathlib.Path(name + ".bin").write_bytes(struct.pack("<" + "I" * len(words), *words))

run(clang, "--target=aarch64-linux-gnu", "-c", sys.argv[1], "-o", "reference.o")
run(objcopy, "-O", "binary", "--only-section=.text", "reference.o", "reference.bin")
ref = pathlib.Path("reference.bin").read_bytes()
got = pathlib.Path("encodings.bin").read_bytes()
if got != ref:
    a = list(struct.iter_unpack("<I", got))
    b = list(struct.iter_unpack("<I", ref))
    for i, (x, y) in enumerate(zip(a, b)):
        if x != y:
            print(f"encoding {i}: generated {x[0]:08x}, expected {y[0]:08x}")
    raise SystemExit("instruction encoding mismatch")
print(f"{len(sections['encodings'])} instruction words match assembler", flush=True)

# The generated routines comprise raw bytes. Assembly here is exclusively
# the test harness and carrier, never the compiler's instruction encoder.
ASM = """
.text
.global _start
_start:
    mov x19, #0xd00d
    mov x20, sp
    mov x21, #0x1234
    fmov d8, x21
    bl generated
    cmp x0, #37
    b.ne fail
    mov x9, #0xd00d
    cmp x19, x9
    b.ne fail
    mov x9, sp
    cmp x9, x20
    b.ne fail
    fmov x9, d8
    cmp x9, x21
    b.ne fail
    mov x0, #37
    b exit
fail:
    mov x0, #1
exit:
    mov x8, #93
    svc #0
.p2align 2
generated:
    .incbin "execute.bin"
"""
ABI = """
.text
.global _start
_start:
    adr x0, object
    adr x1, type
    bl generated
    mov x8,#93
    svc #0
.p2align 2
generated:
    .incbin "abicalls.bin"
method1:
    mov x0,#37
    ret
.data
.p2align 4
    .quad method1
    .quad 0
type:
    .space 24
    .quad type
    .quad type
    .space 120
    .quad type
object:
    .quad 0
"""
TRAP = """
.text
.global _start
_start:
    bl generated
    mov x8,#93
    mov x0,#0
    svc #0
.p2align 2
generated:
    .incbin "{name}.bin"
"""


def execute(name, source, expected_status):
    pathlib.Path(name + ".S").write_text(source)
    run(clang, "--target=aarch64-linux-gnu", "-fuse-ld=lld", "-nostdlib",
        "-static", name + ".S", "-o", name)
    result = subprocess.run([qemu, "./" + name], capture_output=True)
    if result.returncode not in expected_status:
        raise SystemExit(f"{name}: status {result.returncode}, stderr {result.stderr!r}")
    print(name, result.returncode, flush=True)


execute("execute", ASM, (37,))
execute("abicalls", ABI, (37,))
execute("advanced", TRAP.format(name="advanced").replace("mov x0,#0", "nop"), (37,))
AGG = """
.text
.global _start
_start:
    adr x0, input
    adr x1, copy
    bl generated
    mov x8,#93
    svc #0
.p2align 2
generated: .incbin "aggregate.bin"
.data
.p2align 4
input:
    .quad 7, 9
    .quad 0x4008000000000000, 0x4010000000000000
    .quad 11,22,33
copy: .space 32
"""
execute("aggregate", AGG, (37,))
for name, trap in (("overflow", 138), ("divzero", 139), ("muloverflow", 138),
                   ("divoverflow", 138), ("bounds", 135), ("narrow", 134), ("fpnan",134), ("fpoverflow",134), ("fpresize",134)):
    assert (0xd4200000 | trap << 5) in sections[name]
    execute(name, TRAP.format(name=name), (-signal.SIGTRAP, 128 + signal.SIGTRAP))

# The same raw generated instructions can be carried in a native Apple arm64
# Mach-O object. The actual Darwin executable loader is a separate milestone.
pathlib.Path("macho.S").write_text('.text\n.globl _generated\n.p2align 2\n_generated:\n.incbin "execute.bin"\n')
run(clang, "--target=arm64-apple-macos11", "-c", "macho.S", "-o", "macho.o")
magic, cpu = struct.unpack_from("<II", pathlib.Path("macho.o").read_bytes())
assert magic == 0xfeedfacf and cpu == 0x0100000c
print("ARM64 generated code, traps, ABI calls and Mach-O carrier passed")
