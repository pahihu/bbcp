# Apple Silicon cross-compiler milestone

This backend emits C for standalone Component Pascal modules using BBCP's parser
and type checker. Clang lowers that C to the Apple arm64 ABI and produces Mach-O
output. The Component Pascal translation runs on BBCP's Linux amd64 interpreter.

## Build a program

Build the existing Linux amd64 interpreter with `./build-linux-amd64`, then
translate a `.cp` or `.odc` source file on that host.

```sh
./Dev/Arm64/emit-c Check/DarwinArm64/Smoke.cp smoke.c
```

Set `BBCP_AMD64_INTERP` to the path to `run-BlackBoxInterp` if the interpreter
is outside `build/linux-amd64`.

Copy `smoke.c` to an Apple Silicon Mac with the Command Line Tools installed
and build it there.

```sh
xcrun clang -arch arm64 smoke.c -o smoke
./smoke
echo $?
```

The smoke program exits with status 37.

## Supported source

A program is a standalone module with an exported
`PROCEDURE Main* (): INTEGER`. Its module body runs before `Main`, and its
`CLOSE` body runs after `Main` returns.

The backend accepts signed integer and Boolean variables, direct procedures
including recursion, scalar value and variable parameters, assignment,
usual integer arithmetic including floor `DIV` and `MOD`, comparisons,
short-circuit Boolean expressions, conditionals, `WHILE`, `REPEAT`,
`LOOP` with `EXIT`, `RETURN`, and `ASSERT`. Integer overflow and invalid
division trap. Unsupported constructs are reported before the generated C
is published.

## Cross checks

On Linux, `./Check/DarwinArm64/run` verifies an arm64 Mach-O object and executes
the same generated program as an ARM64 Linux executable under QEMU. It uses
Clang, LLD, Python 3, and QEMU user-mode emulation. Set `CLANG` or
`QEMU_AARCH64` to specify alternate executable paths.

## Work remaining

The standalone emitter has no support for imported modules, compound types,
floating-point values, or native calls. A self-hosting port needs the full
language and runtime, including replacement of the x86-specific code in
`Kernel`, garbage-collection stack handling, and an arm64 module format and
loader. The macOS platform services and GUI also need implementations.

[Apple arm64 calling conventions](https://developer.apple.com/documentation/xcode/writing-arm64-code-for-apple-platforms)
