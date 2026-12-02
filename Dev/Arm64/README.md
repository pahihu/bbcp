# Apple Silicon cross-compiler and native modules

This backend emits C for standalone programs and loadable modules using BBCP's
parser and type checker. Clang lowers that C to the Apple arm64 ABI and produces
Mach-O output. Component Pascal translation runs on BBCP's Linux amd64
interpreter. The Darwin host and the libraries it loads run as arm64 code.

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

## Build and run native modules

On the Linux amd64 build host, pass the source files in dependency order. Use a
new output directory.

```sh
./Dev/Arm64/emit-modules generated \
    Check/DarwinArm64/NativeCounter.cp Check/DarwinArm64/NativeWorker.cp
```

Copy `generated` into the repository checkout on the Apple Silicon Mac. With the
Apple Command Line Tools installed, run the following from the repository root.

```sh
make -C Darwin/arm64 all ocf MODULES="$PWD/generated"
Darwin/arm64/build/bbcp-run "$PWD/generated" NativeWorker Main
echo $?
```

The example exits with status 41. The `ocf` target creates files such as
`generated/Native/Code/Worker.ocf` in the same subsystem layout used by
BlackBox. The loader checks the architecture and module identity, then gives
the enclosed, byte-for-byte arm64 Mach-O library to `dyld`. The loader also
accepts the earlier flat `.dylib` layout when no corresponding `.ocf` is present.
It loads dependencies and checks exported procedure fingerprints before running
a module body. Each module initializes once per load.
The launcher can unload a module once no loaded module imports it. It runs the
module's `CLOSE` body before unloading it. On normal host exit it closes
remaining modules in reverse load order.

To open the module launcher on the Mac, install the native Homebrew GTK 2
Quartz build. Homebrew has deprecated GTK 2 and schedules its formula to be
disabled on August 28, 2027. The CLI works without GTK.

```sh
brew install gtk+ pkgconf
make -C Darwin/arm64 gui
Darwin/arm64/build/bbcp-gtk2 "$PWD/generated"
```

Enter `NativeWorker` in the Module field and run `Main`, `Tick`, then
`Main` again. The results are 41, 0, and 42 in the same process.

[Homebrew GTK 2 formula](https://formulae.brew.sh/formula/gtk%2B)

## Open and edit documents

Use **Open Document** in the launcher or pass a document path after the module
directory.

```sh
Darwin/arm64/build/bbcp-gtk2 "$PWD/generated" Text/Mod/Models.odc
```

The document window supports find, save, and save as for BlackBox documents
whose main view is a standard text view. A single-style document can be edited
as a whole. In mixed-style documents, each save may change one text run and
must leave at least one character in that run. Embedded views appear as
protected placeholders. The editor keeps formatting, embedded stores, and
other document data in the saved file. Saving to the same file checks that
it has not changed on disk since it was opened. The document window displays text with
a common GTK font and leaves the original rendering and interaction of stored
views to the full BlackBox GUI. Empty models can be opened as previews.

## Native OCF format

The native version starts with the existing BBCP object tag `FCOo`. Five
little-endian 32-bit words follow. They hold the target (`AR64`), format
version (`1`), module-name byte count, image byte count, and reserved flags
(`0`). The ASCII module name and the Mach-O image follow without padding.
The packer also accepts Mach-O input on Linux for cross builds. Its ELF
carrier uses a separate target for Linux runtime tests.

The legacy i386 and AMD64 OCF formats carry x86 instructions and
architecture-specific relocation data. The Darwin loader identifies these
files and asks for a rebuild. The arm64 compiler still needs the remaining
Component Pascal language and runtime features to rebuild system and editor
modules.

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

Native modules can import and export scalar procedures, including scalar
reference parameters. The compiler uses temporary portable symbol files to
check calls and calculate fingerprints. The CLI and GTK launcher expose
parameterless exported procedures with either no result or an `INTEGER`
result. The loader consumes the native image descriptor in
`Darwin/arm64/module.h`.

## Cross checks

On Linux, `./Check/DarwinArm64/run` verifies an arm64 Mach-O object and executes
the same generated program as an ARM64 Linux executable under QEMU. It uses
Clang, LLD, Python 3, and QEMU user-mode emulation. Set `CLANG` or
`QEMU_AARCH64` to specify alternate executable paths.

On Linux, `./Check/DarwinArm64/run-modules` verifies initialization,
reference parameters, persistent module state, command dispatch, rollback,
unloading and reloading, incompatible imports, and invalid or legacy OCF
rejection. Set `SAVE_GENERATED` to a new directory to keep its generated C
fixtures. Copy that directory to Darwin and pass it to
`./Check/DarwinArm64/run-modules` to run the same checks with Mach-O libraries.

On the Linux amd64 build host, `./Check/DarwinArm64/run-odc` creates a document
in BlackBox, edits it with the Darwin codec, and reopens it in BlackBox. It
also verifies an edit to a checked-in styled document and rejects a truncated
file. This check uses the amd64 interpreter and GLib development headers.

## Work remaining

The backend still needs compound types, pointers, floating-point values, and
native calls before it can translate the compiler and most of the system.
Self-hosting also requires the Darwin runtime services, including the
architecture-specific Kernel and garbage collector. The native module ABI
currently serves this backend's scalar modules. The original reflective
module metadata, full rich-text layout, in-place embedded views, and the
BlackBox desktop still need a Darwin port.

[Apple arm64 calling conventions](https://developer.apple.com/documentation/xcode/writing-arm64-code-for-apple-platforms)
