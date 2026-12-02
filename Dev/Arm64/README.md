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

The backend emits C for signed integers, characters, Booleans, sets, IEEE
binary32 `SHORTREAL`, and binary64 `REAL`. It supports arithmetic and
comparisons, floor `DIV` and `MOD`, `ENTIER`, `CASE`, loops, `ASSERT`,
and nested procedures that reference locals in their enclosing scopes.

Fixed arrays and records use C aggregates. Records support the frontend's
default layout, inheritance, `IS`, explicit type guards, `WITH`, type-bound
procedures, and super calls. Clang checks sizes and field offsets.
Imported records keep their defining module's size and field offsets even
when some fields are private. Record references carry the dynamic type tag.
Record value parameters carry a snapshot of the value. The backend supports one-dimensional
open arrays passed by reference, character string literals and copies,
pointer allocation and dereference, and noncapturing procedure values.
Array bounds and pointer dereferences are checked. `NEW` uses zero-initialized
allocations. By default these allocations live for the process lifetime.
Where Boehm GC is available, pass `CPPFLAGS=-DBBCP_USE_BOEHM_GC` and include
`-lgc` in `LDLIBS` to use its conservative collector.

Native modules can import and export scalar constants, named types,
variables of supported scalar, pointer and fixed aggregate types, and
procedures with scalar, pointer or record parameters and one-dimensional
open arrays of scalars passed by reference. The temporary portable symbol
files supply layouts and fingerprints. Native data accessors return the
original module storage. A tagged type used outside its owning module
needs a public record type or a public pointer type naming that record.
A module whose record types have been allocated stays loaded until the
loader shuts down, since live objects can still refer to its method code.
Rebuild callers and suppliers together for procedures that take or return
`BOOLEAN`. Earlier images used a C `int` for `BOOLEAN`. The loader checks a
different fingerprint for these signatures to avoid crossing the two layouts.

A library interface module declared with `MODULE Name ["library"]` can
provide fixed-signature `[ccall]` declarations. The backend emits C
declarations for the imported symbols, including aliases and callback
types. Clang handles the target C ABI. Specify the native libraries in
`LDLIBS` when building the modules. The library interface supplies symbol
metadata and does not become an OCF dependency. See
`Check/DarwinArm64/HostMath.cp` and `Check/DarwinArm64/HostSort.cp` for
native calls and a callback.

The CLI and GTK launcher expose parameterless exported procedures with no
result or an `INTEGER` result. The loader consumes the native image descriptor
in `Darwin/arm64/module.h`.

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

`./Check/DarwinArm64/run-backend` exercises the additional language features,
native calls to `sqrt` and `frexp`, a `qsort` callback, and the unmodified
`System/Mod/Utf.odc` across a module boundary. Set `SAVE_GENERATED` on Linux
and pass that directory as an argument to run the same check on Darwin.

## Darwin math and Kernel primitives

`Darwin/Mod/Math.cp` and `SMath.cp` implement the BlackBox math interfaces
in Component Pascal with fixed-signature calls to libm. In a Darwin
translation batch use `DarwinMathLib.cp` before `Math.cp` and
`DarwinSMathLib.cp` before `SMath.cp` in place of the x87 source modules.
Link the generated libraries with `LDLIBS=-lm`.

`DarwinKernel.cp` implements block stepping and memory clearing in
Component Pascal. It delegates stack bounds, resetting the floating-point
environment and scalar reflective calls to `Darwin/arm64/kernel.c`.
The call bridge takes an address, result kind and parallel arrays of
argument kinds and value bits. Pointers use address bits. Floating-point
arguments and results use their IEEE bit representations. The bridge
uses libffi for fixed signatures with scalar and pointer arguments.

Run `./Check/DarwinArm64/run-runtime` with the Linux interpreter and
libffi development headers. It tests cross-module records and variables,
pointer and record-reference dispatch, super calls, the unmodified
`System/Mod/Dates.odc` with a derived date hook, math corner cases and the
Kernel call bridge. Copy the generated C with `SAVE_GENERATED`, then pass
that directory to the same script on Darwin to use the SDK's libffi.


## Original Kernel integration seed

`Darwin/Mod/port-kernel-source.py` takes the plain-text 64-bit Kernel source
exported from `System/Mod64/Kernel.odc` with POSIX variants selected, and
writes a separate CP source. It substitutes `Next`, `MarkLocals`, `Call`,
`InitFpu` and `Try`, and routes software trap information to the existing
`HandleTrap`. It does not modify the original ODC. It retains
`MarkGlobals`, `Mark`, `CheckCandidates`, `Sweep`, and the original
finalizer and cluster algorithms. The generated port seed is not yet
compilable by the ARM64 backend.

The root scanner visits the current thread's nonvolatile ARM64 registers
and overlapping stack words (four-byte steps, matching the existing
collector). The existing candidate buffer, sorting, interior-pointer rules
and mark routine remain the responsibility of Kernel. Scan failure traps
before sweep. Do not use this for a multithreaded heap or to scan an
alternate signal stack.

`Kernel.Signature` uses the packed layout actually emitted by
`DevCPE.OutSignature` (64-bit result type, 32-bit count, 12 bytes per
parameter). The bridge handles scalar value/reference parameters, pointer
and procedure descriptors, the C backend's indirect record value and
address/tag record reference convention, and one-dimensional open array
references with an address/length pair. The descriptor pointers must
refer to valid resident metadata. The supplied size bounds the packed
signature itself, not the referenced metadata. This is not an OCF
validator. Unsupported modes/types or a mismatched parameter count
are rejected before the call. In particular, fixed arrays, ANYREC,
variadics, and BYTE (encoded as type zero, also used for no result)
need additional backend metadata; do not use this bridge for them.
The bridge is for the C backend ABI, not the legacy amd64 stack ABI.

Build one shared runtime with `make kernel-shared`; link participating
modules against it and set `CPPFLAGS=-DBBCP_USE_KERNEL_TRAPS` and
`CFLAGS="-O2 -Wall -Wextra -fno-omit-frame-pointer"`. Do not link a
private runtime object into each module when enabling traps. Generated
HALT/ASSERT and runtime guards then pass their trap numbers to the
native bridge. A protected Try invokes its reporting callback on the
live stack, restores the outer thread-local trap context, and unwinds
only the protected activation. Unprotected software traps abort.
Hardware signal faults are not recovered, and this does not supply a
hardware trap unwinder.

`Check/DarwinArm64/run-runtime` tests the bridge through generated CP
modules and through a C fixture with a record reference, open array,
root held in a nonvolatile register, and nested Try contexts.

## Work remaining

The full Kernel cannot yet be translated: the backend's private
`cp_header` and `cp_type` are not the original Kernel block and type
descriptors. Do not connect `cp_allocate` to the old collector until
the allocation/header layout, pointer maps, module globals, finalizers
and unload lifetimes agree. A real Darwin Platform implementation
(virtual memory, bootstrap/module metadata, stack/frame discovery,
hardware trap handling and thread policy) is also still needed. The
floating-point environment uses the platform default rather than x87
control-word behavior. The source integration seed retains remaining
compiler-specific routines including COM and bootstrap code; it is not
a full system build.

A self-hosting rebuild also needs broader array and string semantics and the
remaining platform services. Full rich-text layout and interactive embedded
views still need to be ported.

[Apple arm64 calling conventions](https://developer.apple.com/documentation/xcode/writing-arm64-code-for-apple-platforms)
