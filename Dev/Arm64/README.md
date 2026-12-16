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
The current bootstrap allocator is still separate from the original
Kernel cluster heap. The optional Boehm mode is transitional, not the
target collector. Where Boehm GC is available, pass
`CPPFLAGS=-DBBCP_USE_BOEHM_GC` and include `-lgc` in `LDLIBS`.
One-dimensional heap arrays with eight-byte-aligned elements and nested
fixed array elements are rejected for now: the original payload offset
28 is only four-byte aligned, so a C-level typed access would not be
portable. The direct machine-code backend must implement those accesses.

Native modules can import and export scalar constants, named types,
variables of supported scalar, pointer and fixed aggregate types, and
procedures with scalar, pointer or record parameters and one-dimensional
open arrays of scalars passed by reference. The temporary portable symbol
files supply layouts and fingerprints. Native data accessors return the
original module storage. Native module ABI 2 replaces ABI 1; rebuild all
modules together, including earlier OCF carriers. The loader rejects v1
module descriptors even though the OCF container structure is unchanged. A tagged type used outside its owning module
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

## Canonical Kernel object ABI (bootstrap stage)

The generated record descriptor now has the original 64-bit Kernel.Type
prefix. Its first eight bytes hold size and pad, followed by the module
pointer, packed id, pad, sixteen ancestor addresses, and field-directory
pointer. The pointer map begins at byte 160. It includes inherited and
private imported pointers and pointers in fixed arrays. For N ordinary
pointers the terminator is -(4*N+4), followed by the interface-pointer
terminator -1. COM/interface pointer maps remain unsupported. The method
table is in descending address order before the descriptor, with slot 0
reserved for FINALIZE and an all-ones marker before the table. Method
numbers follow the original amd64 compiler's tree traversal.

A generated record allocation has an eight-byte tag at object-8 and the
original minimum 32-byte, 16-byte-rounded block stride. Tagged heap arrays
use the original last/actual/first header with dimension lengths and
contiguous elements, including the array flag in the tag. Open-array
formal arguments still use the temporary C address/length view; they are
not heap objects.

Global variables now occupy a module data structure with offsets relative
to its varBase and the module descriptor supplies ptrs and nofptrs. The
descriptor also supplies the module name, type names and ownership
addresses. Full field and export directories, code/reference ranges,
import table, registration and reflective signatures for generated
modules are still to be emitted. The bootstrap loader's BbModule
descriptor remains in use; it is NOT Kernel.Module registered in the
system module list.

The allocation is still bootstrap calloc (optionally Boehm) and the
bootstrap owner has a separate conservative unload pin. **Do not
register these allocations with the existing collector.** They are
layout-compatible blocks, not cluster-managed allocations. Full Kernel
integration must route NEW to Kernel.NewRec and Kernel.NewArr after the
collector and module registry are available; NewArr's descriptor/address
argument and its SHORT(ADR(...)) conversions need to be made
pointer-width-safe. The permanent Kernel implementation determines
finalization and unload eligibility, not the bootstrap pin.

`Check/DarwinArm64/CanonicalAbi.cp` checks actual descriptor bytes,
method-table marker and inheritance, private pointer maps, Module.ptrs,
the record header, one-dimensional integer arrays and fixed pointer
arrays. It runs with the existing runtime suite.

## Direct ARM64 machine-code foundation

`Dev/Arm64/CPLarm64.cp` (DevCPLarm64) and
`Dev/Arm64/CPCarm64.cp` (DevCPCarm64) are the first two direct
machine-code modules, written in Component Pascal. They compile with the
existing native amd64 compiler. They emit 32-bit AArch64 instruction
words directly, without an assembler or C code generation.

DevCPLarm64 provides typed constant/register/memory operands and checked
bit-field encoding of integer operations,
immediate/variable shifts, signed and unsigned loads, unscaled and paired
memory operations, PC-relative addresses and literals, branches, scalar
FP operations and conversions, BRK and SVC. Signed branch and memory
displacements are checked before encoding, rather than truncated.

DevCPCarm64 provides:
- bounded instruction buffers, labels, local branch fixups and explicit
  external CALL26/JUMP26/PAGE21/LOW12 relocation records;
- materialization of full-width integer constants, typed integer/FP
  operand loads and stores, checked integer narrowing and arithmetic,
  and signed floor DIV/MOD;
- separate volatile and nonvolatile integer/FP register pools, with x18,
  frame/link registers and argument registers excluded from allocation;
- 16-byte-aligned stack frames, x29/x30 linkage, preservation of used
  x19..x28 and d8..d15, explicit pointer spill/reload slots;
- scalar arguments in separate x0..x7 and v0..v7 banks, Darwin packed
  stack arguments and generic AAPCS64 eight-byte stack slots;
- explicit nil/bounds/type guards and original Kernel.Type-based method
  dispatch (tag at object-8, ancestor table at +24, method n at -8*(n+1)).

The relocation records are an intermediate representation, not yet
written into OCF or applied by a Darwin linker. The original low-level
register pool remains useful to codegen callers; the advanced allocator
and direct syntax-tree lowering are described below. The modules do not
yet replace Arm64C.cp as the full system compiler.

### Test the direct machine-code modules

On Linux with an amd64 BBCP interpreter, LLVM/Clang, LLD, llvm-objcopy and
AArch64 QEMU user-mode available:

```sh
BBCP_AMD64_INTERP=/path/to/run-BlackBoxInterp \
    CLANG=clang LLVM_OBJCOPY=llvm-objcopy QEMU_AARCH64=qemu-aarch64 \
    ./Check/DarwinArm64/run-machine
```

The test compiles the CP modules using the native amd64 interpreter,
compares the instruction words against independent assembler mnemonics,
then executes the raw CP-generated instruction bytes under AArch64
QEMU (the assembler only carries the raw bytes and supplies a test
entry point). It verifies local calls, backward/forward branches,
callee-preserved GPR and FP state, SP restoration, unaligned memory
access, explicit GC spills, floor DIV/MOD, checked arithmetic, canonical
record/method lookup, Darwin scalar stack argument packing, and trap
codes. Encoder errors and unresolved local labels must trap as
precondition failures. The same raw instructions are also carried in
an arm64 Mach-O object; that is not native macOS execution.

The maintainer publishes an optional prebuilt amd64 Linux seed at
https://github.com/pahihu/bbcp/releases/download/201202/bbcp-linux-amd64-2.0-a1.tgz .
Use the compatible interpreter from that release as
`BBCP_AMD64_INTERP` to avoid rebuilding the i686 seed in every session.
A source rebuild is still required when verifying compiler self-hosting.

## Advanced direct backend and first DevCPVarm64 lowering

The direct emitter now provides virtual-value spilling in
`DevCPCarm64`: `BeginAllocator`, `NewValue`, `ReadValue`,
`WriteValue`, `Unpin`, `FreeValue` and `FlushValues`. A value
has a reusable eight-byte FP-relative home. A register is pinned only
while emitting the current operation; register pressure automatically
evicts an unpinned value and stores it to its home. Reloading a live
value is automatic. The allocation pool uses volatile GPR/FP registers,
so all live values are flushed before calls or control-flow joins.
The frontend still supplies value lifetimes and a maximum simultaneous
value count; this is not a whole-program liveness or graph-coloring
optimizer. An exhausted pinned register pool or home capacity fails
explicitly instead of clobbering live operands.

Tagged pointer temporaries are marked as roots. Root homes are initialized
to zero, populated at safepoints and erased on lifetime end. Scalar
pointer arguments remain in their homes until the call returns. These
are ordinary conservative stack roots for the original Kernel collector,
not a new heap or a shadow stack. The original collector, descriptor
registration and dynamic module metadata are not yet connected to the
direct code generator. Automatic pointer discovery for compound locals
and unlowered AST forms remains work for the full frontend integration.

The call layer now classifies ordinary aggregates up to 16 bytes,
homogeneous float/double aggregates of one to four members, large
caller-owned indirect copies, and direct/indirect return values
(including the x8 result buffer). Exact-size copies avoid overreading
partial words. Darwin named scalar and HFA stack packing is distinct
from rounded ordinary aggregate slots. Darwin unnamed arguments are
stack based, with default C promotions checked at placement.
DarwinVaStart/Scalar/Aggregate support the variadic callee cursor.
The caller supplies HFA classification, stable aggregate addresses,
copy/result buffers, and non-destructive argument moves. SIMD vectors,
C++ nontrivial aggregate types, generic AAPCS64 register-save-area
va_list traversal and full aggregate/variadic AST lowering are not yet
implemented. See Apple ARM64 ABI and Arm AAPCS64 specifications.

CheckedFloatToInt supports floor/truncation to signed 32/64 bits,
rejecting NaN, infinity and out-of-range values before FCVTZS.
CheckedFloatResize checks the finite binary32 range before narrowing
binary64. These are conversion checks, not a global policy trapping
every IEEE floating-point arithmetic operation.

The native runtime exports TryNative and NativeContext. Native recovery
is explicit and bounded by a readable executable ARM64 code range.
It uses an alternate signal stack, captures machine context from
SIGTRAP/SEGV/BUS/ILL/FPE, decodes BRK's immediate, then unwinds to a
protected command boundary before executing the report hook. Raw PC,
SP and FP are diagnostic only; the live-frame walker receives zero
SP/FP after unwind. It does not take over pre-existing custom signal
handlers, recover arbitrary foreign-library faults, or execute Kernel
callbacks in a signal handler. Signal dispositions are restored after
the last protected native scope. The OCF loader must supply trusted
code ranges and integrate command boundaries before this is the
normal Kernel.Try path. Linux AArch64 recovery is tested; Darwin's
ucontext adapter requires verification on a real Darwin system.

`Dev/Arm64/CPVarm64.cp` (DevCPVarm64) now uses the real DevCPP/
DevCPB/DevCPT checked syntax tree and emits direct AArch64 instructions
through DevCPCarm64. The initial standalone subset supports scalar
locals, named scalar procedure calls (including recursion and stacked
arguments), integer/FP arithmetic, comparisons, short-circuit booleans,
IF/WHILE/REPEAT/LOOP/EXIT, RETURN, HALT/ASSERT, scalar conversions,
and nil/pointer values. Unsupported declarations and operations fail
without replacing output. It does not yet lower globals, imports,
module initialization, nested routines, VAR/open-array parameters,
aggregate types or allocation/record operations, and does not emit OCF
or complete reflective metadata.

### Direct compound and module lowering

The next standalone stage supports zero-initialized global and local static
storage, default-layout records (including inherited fields), fixed arrays,
checked indexing, record pointer dereference, same-type aggregate assignment
with overlap-safe copies, scalar and fixed-array VAR parameters, lexically
nested named procedures and recursive static links. The module BEGIN body
runs before Main, and CLOSE runs after Main without losing its result.

This is deliberately an internal standalone ABI: x28 points to the module
activation's storage, and nested calls pass the lexical parent storage base
in x8. The outer entry saves/restores x28. The hidden static link is stored
at offset zero of each procedure's local storage. All compound storage is
zeroed before execution and stays on the ordinary stack. Address temporaries
are conservatively rooted and survive calls through the existing spill
allocator. Neither x28 storage nor the static-link convention constitutes
registered Kernel.Module metadata or a foreign-call ABI. No new heap
objects are allocated; descriptor-dependent operations remain unsupported.
The layout uses the existing AMD64 frontend type-size procedure, rather
than defining a new record layout.

Remaining frontend work includes smaller scalar forms, multidimensional and heap open arrays,
record VAR parameters with tags, aggregate results,
NEW through the original Kernel, type guards/dispatch, imports, native
calls and variadics. DevCPE and the native loader/linker are not connected
yet; the raw image is not a loadable OCF. The activation's global offsets
must ultimately refer to Kernel.Module.varBase and carry a pointer map
before module registration and original GC integration.

The original QEMU test now also executes DirectCompound and checks that
unsupported allocation leaves existing output untouched. A separate
instruction-emulation regression can run without LLVM/QEMU:

```sh
python3 -m pip install unicorn
BBCP_AMD64_INTERP=/path/to/run-BlackBoxInterp sh Check/DarwinArm64/run-direct-emulated
```

It checks both smoke/compound return values, stack and x28 preservation,
negative indexing (BRK 135), and nil record access (BRK 203). This is
instruction emulation, not real Apple Silicon/macOS verification.

Run the direct tests on the compiler host:

```sh
./Check/DarwinArm64/run-machine
./Check/DarwinArm64/run-direct
```

For a standalone raw binary use `Dev/Arm64/emit-direct`. The CP
translator emits signed instruction words; the script serializes them
as little-endian bytes. The test harness provides a tiny ELF carrier,
not a production linker. `run-native-trap` builds the native recovery
fixture on Linux with an ARM64 C compiler/sysroot and libffi; set
AARCH64_CC and QEMU_AARCH64 or QEMU_LD_PREFIX as appropriate.

## Replacing the C backend

Implement a direct AArch64 backend in Component Pascal while retaining
the C backend as a cross-compile bootstrap and semantic oracle until
self-hosting succeeds:

1. **Target registration and layouts**: add a distinct ARM64 processor ID,
   architecture selector and compiler entry point; share the 64-bit
   data-layout implementation with AMD64 rather than marking ARM code as
   AMD64. Separate target architecture from pointer width in DevCPM,
   DevCPT and DevCPE.
2. **DevCPLarm64** (initial encoder implemented): define operand representations, integer/FP register
   classes, addressing modes and immediate encodings. Add a testable
   encoder for loads/stores, ALU operations, branches, FP instructions,
   calls, prologues and epilogues.
3. **DevCPCarm64** (initial primitives implemented): implement register allocation, stack frames and
   spills, integer overflow and floor DIV/MOD, FP operations and
   conversions, procedure calls, type guards, method dispatch, and
   allocation calls. Keep SP 16-byte aligned, respect reserved x18
   and callee-saved register rules, and preserve GC roots across
   allocation/collection safepoints.
4. **DevCPVarm64**: lower the complete checked syntax tree (not just
   the current C subset): records, unaligned data, arrays, open arrays,
   VAR/IN/OUT, nested procedures/static links, sets, strings,
   SYSTEM operations, finalizers, traps and native calls. Define the
   internal CP calling convention explicitly and use Apple's ABI
   at foreign-call/callback boundaries. Keep Kernel.Call consistent
   with the chosen internal convention, including aggregate and open
   array arguments.
5. **DevCPE and loader/linker**: use the existing metadata, fingerprints,
   object directories and reference format, extend OCF relocations
   for ARM64 branches, addresses, imports and literal pools. Extend
   the native linker with Mach-O ARM64 output, symbol/import
   resolution, module startup and termination; enforce code/data
   protection and instruction-cache synchronization. Select and test
   a Darwin-supported executable mapping/signing policy for dynamic
   code; do not assume arbitrary writable executable mappings.
6. **Darwin platform and original Kernel**: implement VM/cluster
   reservation, stack discovery, trap context and lifecycle hooks;
   remove x86-only instructions or replace them with portable CP or
   narrowly scoped ARM64 routines. Register complete Kernel.Module
   descriptors before initialization, route allocation through the
   original heap, preserve original finalizers and unload checks.
   Test repeated collection, interior roots, finalization and unloading.
7. **Bootstrap**: compile the compiler and required system modules
   from the working amd64 host using the new direct backend, run
   the resulting ARM64 compiler, rebuild all system/compiler modules
   with it, and repeat with the rebuilt compiler. Verify the native
   loader and editor on Apple Silicon. Only then retire the
   temporary C backend as the normal build path.

The current source integration seed still contains machine-dependent
Kernel code, including COM and bootstrap operations, and is not a full
native Kernel build. The direct backend, original collector registration,
hardware traps, full reflective metadata and rich document GUI remain
work items.

[Apple arm64 calling conventions](https://developer.apple.com/documentation/xcode/writing-arm64-code-for-apple-platforms)

### Standalone aggregate and open-array lowering

The direct CP backend now supports fixed-array and record value parameters
of the same frontend type, and one-dimensional open arrays with supported
fixed-size elements (value, VAR and IN). Fixed and open-array values are
snapshotted when each actual argument is evaluated, before evaluating the
next actual. Fixed aggregates are copied again into the callee's local
storage; an open-array value uses its caller-owned snapshot in place. No
pointer to the temporary storage escapes a call. The original stack pointer
is restored after the call, including nested calls and stack arguments.

This is an **internal CP calling convention**, not the Apple foreign
aggregate ABI. Fixed aggregates pass an address; an open array passes a
data address followed by a 32-bit element count. An open-array parameter
home has the address at offset 0 and the count at offset 8. Each value
snapshot is 16-byte stack aligned; the standalone implementation checks
a 30,000-byte per-open-copy limit (BRK 135). Open views do not use
Kernel's heap array header. Indexing and LEN use the runtime element count;
multidimensional open arrays, heap-array designators, whole-open-array
assignment and dynamically tagged record parameters remain unsupported.
The current DevCPP.FormalParameters rejects Comp result types (error 54);
aggregate result lowering requires an explicit frontend language extension,
not merely a backend change.

Optional diagnostic pointer maps:
```sh
sh Dev/Arm64/emit-direct input.cp output.bin roots.txt
```
The text contains the global area size, managed pointer count and that many
byte offsets, then interface pointer count and that many offsets. The walker
uses the canonical DevCPE.FindPtrs rules and the existing LP64 record/array
layout, including inherited fields and hidden pointer markers. The offsets
are relative to the standalone global area; they are **not** OCF module
offsets and are not registered with Kernel. DevCPE must apply its module data
bias, emit the original module/type descriptors and link them before the
original GC handles any allocations. The diagnostic map is not a new heap
ABI or a substitute for the original descriptor writer (see the native OCF section below).

DirectParams checks argument evaluation order, value independence, nested
and forwarded open arrays, LEN, and stack arguments. DirectRoots verifies
a global pointer, inherited record fields and nested fixed arrays of
pointers. OpenBounds checks the upper bound trap. The existing raw image
still rejects imports, dynamically tagged records and NEW; object mode is described below. No changes to
Kernel.NewRec, Kernel.NewArr, Kernel.Type, the collector, or heap blocks
have been made in this stage.

### Direct native OCF integration (processor 13)

The direct backend has an additional object mode. Use the native AMD64
compiler as the cross-compiler host:

```sh
export BBCP_AMD64_INTERP=/path/to/run-BlackBoxInterp
Dev/Arm64/emit-ocf /tmp/native-ocf \
  Check/DarwinArm64/NativeOne.cp Check/DarwinArm64/NativeTwo.cp \
  Check/DarwinArm64/NativeTypes.cp
```

The output directory must not exist; inputs must be in dependency order.
Only ARM64 OCFs and matching portable symbol files are published. The
wrapper verifies that every import has an ARM64 object in the input set,
rather than silently picking up a host AMD64 symbol or library. Foreign
and COM imports remain unsupported.

**This is the original OCF format, not the earlier dlopen container.**
The file starts with the original OFtag and processor 13. The existing
AMD64 target remains processor 12; neither target may load the other's
machine code. `make-cpe` exports the actual repository Dev/Mod/CPE.odc
using BlackBox, then generates a temporary DevCPEarm64 source in which
the LP64 layout predicates are shared between 12 and 13, only AMD64 emits
its unwind block, and ARM64 adds an absolute code-reference helper.
This temporary module avoids replacing the host's loaded DevCPE and
does not introduce a second permanent descriptor writer. The original
ODCs remain unchanged. The native compiler should eventually consolidate
this source transformation into the original compiler target-selection
machinery.

DevCPVarm64 uses the existing AMD64 frontend layout and allocation pass
on the host, then emits ARM64 instructions. Module global offsets follow
DevCPE's existing negative-offset convention, with the original dsize
bias. The native OCF entry point is BEGIN; CLOSE is emitted separately
and recorded in Kernel.Module.term. Procedures have byte-offset exports,
not internal label numbers. Main is no longer required in object mode.

An external address is an aligned 64-bit literal skipped by a branch,
loaded using LDR (literal). DevCPE's existing absolute fixup-chain
encoding relocates the slot, including imports, descriptors, global
addresses and Kernel allocation entry points. Calls use BLR for imported
procedures; local calls still use resolved BL. This does not depend on
a cross-module branch range or placing data and code within 2 GB.

The original writer emits type descriptors (including inherited base
links, method table marker/FINALIZE slot, field directories and pointer
maps), export/import fingerprints, signatures and module pointer maps.
Tagged VAR/IN record parameters carry address plus descriptor; a heap
record obtains the tag from object-8, and a forwarded parameter preserves
its incoming tag. Record IS uses the canonical base descriptor table.
Pointer and record guards now compare the original descriptor base-table
entry (or the descriptor itself for an exact-type guard); failed checks
emit BRK 132 or 133 respectively. Pointer IS reads the dynamic descriptor
at object-8, masking the two GC tag bits, with the existing nil trap 203
for a null dynamic pointer. A guarded VAR record retains its original
dynamic descriptor when forwarded. Layout validation skips imported
hidden-pointer marker pseudo-fields, while pointer-map emission still
includes their offsets. Type-bound procedures in direct OCF mode now use the original frontend
method numbering and CPE method table. Calls lower the pointer receiver
or tagged VAR receiver, resolve the slot at descriptor - 8*(slot+1),
and preserve the receiver (and target address) across argument evaluation.
Superclass and static calls use the corresponding static descriptor;
nil receivers trap. The original writer emits inherited/overridden slots
and FINALIZE at descriptor - 8. The inherited finalizer is tested by invoking
that slot with the original Kernel ABI; execution by the actual collector
has not yet been verified. COM and interface dispatch remain unsupported.

NEW is now lowered in OCF mode for supported tagged records and fixed
or one-dimensional dynamic arrays of supported scalar elements. The
reference is to the original DevCPE.KNewRec/KNewArr link group; no C
allocation implementation is used. Kernel returns NIL on allocation
failure; the generated code skips dimension storage in that case. Fixed
heap arrays access data at header+24; one-dimensional dynamic heap arrays
read or write len0 at header+24 and access data at header+28. The original
NewArr element codes are used. Multidimensional heap arrays, record
elements and interface-pointer arrays remain unsupported. Standalone raw
mode still rejects NEW.

The original collector has strictStackSweep=TRUE. Interior addresses
alone do not anchor objects. The allocator now retains the exact managed
pointer as an owner of a derived designator until that designator is
released. FlushValues spills this owner across nested calls (including
allocation). This is not a replacement collector and does not prove
complete collection safety; real collection/finalization and module
unload tests remain to be performed.

#### Source preparation for original StdLoader and Kernel

```sh
Dev/Arm64/prepare-native-loader "$BBCP_AMD64_INTERP" /tmp/native-loader-source
```

This exports the original System/Mod64/Kernel.odc and Std/Mod64/Loader.odc
as text, makes the minimum source-level ARM64 integration changes and
leaves the original ODCs untouched. The generated sources:

- select processor 13, maintaining the original Module, Type, Signature
  and heap layouts;
- use S.ADDRESS for module-memory allocation, protection and release
  addresses, eliminating the signed-32-bit truncation in the AMD64 API;
- widen only the NewArr element code/descriptor argument to S.ADDRESS;
  element counts, dimensions, heap headers and collector logic remain
  unchanged;
- restrict StdLoader fixups to absolute and copy (the emitted subset),
  check fixup bounds, alignment, sentinel and chain length, check header
  sizes, and restrict foreign-library imports to supported procedure entries;
- retain the original import binding, Kernel.RegisterMod, protection,
  initialization and error-path deallocation logic.

These are **source integration inputs**, not a completed Darwin Kernel.
The text exports still contain machine-specific code; the host compiler
type check only confirms compatible syntax and interfaces. Do not run
the generated AMD64 validation objects. The ARM64 Kernel requires native
implementations of its machine primitives, reflective Kernel.Call and
Darwin Platform (including executable-memory policy, instruction cache
synchronization and trap/stack hooks). Source exports are not compiled
ODCs and should not simply replace the original ODC files.

#### Tests

```sh
sh Check/DarwinArm64/run-direct-emulated
sh Check/DarwinArm64/run-ocf-emulated
sh Check/DarwinArm64/run-native-loader-source
```

The first two execute actual emitted AArch64 instructions under Unicorn.
The independent OCF test reader applies the original six fixup groups
and use blocks, checks fingerprints, cross-module records and signatures,
and calls module BEGIN/CLOSE with modules more than 128 MB apart. It
verifies descriptor bytes, original global pointer maps, tagged VAR
forwarding, record IS, NewRec/NewArr argument registers, NIL allocation
results, heap-array header offsets and the exact owner pointer on the
stack across a nested allocation after clearing the global pointer.
The allocation hooks return fixed test-fixture addresses only; they are
ABI probes, not a runtime heap or tests of the original GC. The reader
also rejects a wrong machine ID and an incompatible fingerprint.
NativeGuards additionally checks cross-module record and pointer guards, true/false IS, GC mark-bit masking, failed guards (BRK 132), and imported private pointer roots.
The third test compiles the prepared sources with the existing AMD64
compiler only, without executing them.

Remaining: integrate the generated CPE changes into the actual compiler,
native Darwin Platform/Kernel and StdLoader build, reflection/unwind,
additional primitive and SYSTEM operations, collection/finalization and unload
tests on Apple Silicon, executable linking, and native self-hosting.

NativeMethods/NativeOverrides additionally verify virtual pointer and
tagged VAR receivers, cross-module inherited and overridden method slots,
explicit superclass calls, inherited FINALIZE slot invocation, NIL receiver
traps, and a receiver root spilled across nested argument evaluation.
These execute native AArch64 words in the independent OCF test reader,
not the production StdLoader or garbage collector.

### WITH, procedure values and SYSTEM operations

Direct OCF generation supports guarded WITH alternatives (including explicit
empty ELSE and unmatched WITH trap 129). It consumes the frontend's typed
branches rather than rewriting the frontend. Pointer and record tests use
the descriptor comparison already used by IS.

Ordinary Component Pascal procedure values with sysflag=0 occupy one
64-bit code address, never a managed heap pointer. Module-level local and
imported procedures use original absolute code fixups; nested procedure
addresses, foreign calling conventions and interface callbacks are not
supported. Procedure variables, array elements, value/VAR arguments and
procedure-valued results use the existing scalar transport. Indirect calls
evaluate the target once, check NIL (BRK 203), keep the target in its spill
home across argument evaluation and use BLR. This does not implement
foreign callbacks or change module unloading/lifetime policy.

SYSTEM.ADR lowers addressable objects, supported non-nested procedures and
tagged type descriptors; SYSTEM.GET/PUT lower currently supported scalar
types using their exact byte widths. These are explicit unsafe SYSTEM
operations, not an alternative heap API. The subsequent scalar stage adds
VAL/MOVE (see below); register access remains unsupported.

NativeCallbacks/NativeIndirect test imported and local procedure codes,
procedure parameters, arrays and returned values, target snapshot semantics,
NIL calls, WITH pointer/record alternatives, empty ELSE and trap 129.
NativeSystem tests addresses of fields, globals, procedure and descriptor
references, and scalar GET/PUT under original OCF relocation. The independent
reader verifies that procedure code addresses are not emitted as GC roots.

### Narrow scalars, SET, shifts and SYSTEM bit/memory operations

The direct backend now uses the canonical LP64 widths: BYTE/Int8/SHORTCHAR
one byte, Int16/CHAR two bytes, SET four bytes. Signed integer loads sign
extend and character loads zero extend; incoming register/stack arguments
and returns preserve the declared representation. Checked narrowing and
small integer arithmetic emit range checks rather than silently truncating.
The original frontend handles the language's type checking.

SET supports constants (including bit 31), union/difference/intersection/
symmetric difference, complement, IN, dynamic singleton/range, INCL/EXCL
and the original ORD/BITS conversions. Index checks reject values outside
0..31. ASH supports signed counts within the word range, including the
frontend's power-of-two arithmetic optimizations; left shift overflow is
checked by reversing the shift. LSH/ROT support 32/64-bit operands;
narrow logical shifts still reject explicitly. SYSTEM.VAL expression nodes
of equal-size supported scalars preserve the bit pattern (including integer/
float reinterpretation); representation-changing designators follow the
frontend's retyping. General unequal-size VAL expression nodes reject.
SYSTEM.MOVE copies dynamic byte counts, including overlapping ranges, and
zero counts access neither address. Negative dynamic lengths trap.

NEW for scalar arrays now uses additional original Kernel.NewArr codes:
1 SHORTCHAR, 2 Int16, 3 BYTE/Int8, 6 SET, 9 CHAR, 11 procedure address.
The array headers and tag/heap layouts have not changed.
NativePrimitives executes all of these paths and BRK 134/138 negative
tests. Its allocation tests verify entry registers and data layout using
fixed ABI fixture addresses, not a replacement heap.

An attempted native OCF translation of the prepared original Kernel source
still rejects unsupported global declarations; machine-specific x86 inline
procedures (e.g. FINIT, ALLOC, ADDREF, CALLREL, Next) remain present. CASE,
foreign calls, remaining SYSTEM operations and multidimensional/record
arrays are outstanding before the original Kernel can execute natively.

### CASE and multidimensional arrays

CASE evaluates its selector once and branches to grouped labels/ranges
using the existing frontend's validated case list. It emits a linear
comparison dispatch (not a jump table yet), with the original unmatched
CASE trap 130 and distinct explicit empty ELSE handling.

The direct backend supports multidimensional fixed, dynamic and mixed
arrays, up to 16 dynamic dimensions. NEW flattens fixed suffixes and
checks the product of dynamic lengths, passes the original element
code or record descriptor to Kernel.NewArr, and writes dimension words
only on successful allocation. As in the original AMD64 generator
(SetDim/LenDesc), the innermost dynamic length is at +24 and the
outermost at +24+4*(rank-1); data follows the dimension words.
No heap-block or Type layout changes. Record arrays use the original
descriptor and pointer map; untagged and interface-pointer-containing
record elements remain unsupported.

Indexing calculates row-major strides from the original lengths and
checks each dimension. LEN supports dimension arguments. The exact
managed array owner is retained across index evaluation and calls.
Open multidimensional array parameters transport a data address and
32-bit length words in innermost-first order; VAR, IN, forwarding,
and value snapshots use this view, not a new heap representation.
Value snapshot sizes remain bounded by the existing temporary stack
limit. NativeArrays verifies register arguments, NIL allocation paths,
descriptor/length bytes, bounds, overflow, slice forwarding, stack
arguments, value isolation and exact roots; allocation hooks are ABI
fixtures and do not exercise the original collector.

SYSTEM.BIT uses a signed bit-string offset and reads the corresponding
byte. Integer ABS is checked, integer MIN/MAX and floating sign
negation/ABS are implemented. Floating MIN/MAX, narrow logical shifts,
machine-specific register operations, native foreign calls and the
original Kernel's inline x86 primitives remain outstanding.

### Untagged memory and original heap traversal

The direct backend accepts the original frontend's untagged/explicitly
aligned record layouts (not COM or unions), accesses raw record and
fixed-array pointers without a managed heap prefix, and supports raw
one-dimensional untagged array indexing without manufacturing a length
or a GC owner. Untagged record VAR parameters carry only an address.
Raw pointers are not managed roots. NIL checks remain; raw dynamic
arrays have no length contract and LEN/managed NEW remain unsupported.

prepare-native-loader replaces the original x86 Next routine with the
portable Component Pascal implementation of its original stride
calculation. Descriptor tag bits are masked, record/array/free block
sizes rounded with (size + 23) DIV 16 * 16 and a 32-byte minimum, using
wide address arithmetic. No change to Kernel.Type, heap layout or
collector algorithm. The OCF tests extract this actual prepared Next
and the original Erase into NativeKernelMemory, then verify record,
marked record, array, free-block strides, raw memory access, untagged
VAR, NIL traps, no managed raw global roots and addresses above 4 GB.
The actual Kernel remains blocked by x86 code declarations (ADDREF,
ALLOC, CALL, CALLREL, FINIT, FLDCW, FSTCW, PUSH, RELEASE, RETI, RETR).
These are diagnosed explicitly; no placeholder native implementations
or weakened collector contracts are emitted.

On a fresh non-root Debian 13 amd64 workspace, run
`sh Check/DarwinArm64/install-debian-deps` and source
`$HOME/bbcp-deps/env.sh`. This restores Clang/LLVM/LLD, host libffi,
QEMU and a separate target libc/libffi sysroot with a static Linux
AArch64 compiler wrapper for run-native-trap.

### Original Kernel hooks and reflective ABI

The prepared ARM64 Kernel source now removes all x86 [code] declarations.
Call delegates to Platform.NativeCall using exactly the existing packed
Signature and flattened Meta argument slots. MarkLocals delegates only
candidate enumeration to Platform.NativeScan: CheckCandidates, Mark,
MarkGlobals, MarkFinObj and Sweep retain their original implementations.
A failed scan traps instead of permitting Sweep. Platform.NativeFpu
resets the native environment at SetPlatform (before InitHeap) and on
trap recovery. Startup requires the existing BootInfo/modList handoff,
rather than reading an x86 module-list register. GETREG reads logical
SP=4 and FP=5 in the ARM64 emitter; arbitrary register access and PUTREG
remain rejected. The unused x86 ALLOC declaration is removed. The
existing COM entry points explicitly trap on Darwin: COM layout and
reference counting are not supported, not silently replaced.

Darwin/Mod/DarwinPlatformHooks.cp binds the three CP callbacks and
provides Try/GetTrapInfo adapters for the original Platform interface.
A concrete Darwin platform must call Bind in Setup, return Try through
Setup's try parameter and delegate GetTrapInfo. Its other OS methods
(memory allocation/protection, console, dynamic loader, etc.) are still
required. A bounded generated-code hardware Try uses the containing
module's code range and, for the CP adapter, registered RX module ranges.
The directly linked CP modules must also be registered: unlike dynamic
OCFs, they do not pass through ProtectMemExec. This registration is on
the BlackBox CP thread. Foreign-library PCs and unprotected faults are
not recovered. Hardware faults report diagnostic PC but no stale live
FP/SP; saved frames are read through the snapshot API. Software traps
retain the live activation behavior.

DarwinPlatform.Start establishes a protected event-loop invocation and
restarts on a recovered trap, matching the original LinKernel.Start
contract; normal return exits. Nested Kernel.Try/Services.Try retains
its nearer recovery boundary. LinInitConfig.InstallDebug always loads
StdDebug, even if the optional DevDebug loaded successfully: the ported
DevDebug must not install its old stack walker. Missing a viewer causes
Kernel.HandleTrap to call FatalError instead of returning. Test the
relinked full application with Check/DarwinArm64/run-native-loop-trap.
The --smoke release build also runs that regression.

bbcp_kernel_call_signature_cp is separate from the bootstrap
bbcp_kernel_call_signature: the native CP ABI flattens open arrays into
an address plus 32-bit inner-first lengths; the C bootstrap uses a C
aggregate. Fixed-array byte sizes and original type descriptors are
checked; by-value open arrays use bounded, aligned stack snapshots.
Ordinary record values are copied by the generated callee.
Unsupported/ambiguous metadata (e.g. missing untagged descriptors) is
rejected. The bridge is not an untrusted OCF parser and relies on valid
resident descriptors. Native Apple compact stack argument behavior
still needs physical macOS verification; the Linux AArch64 test uses
GPR-passed flattened arrays.

NativeKernelHooks compiles the actual prepared Call, MarkLocals and
InitFpu into native OCF and exercises the hook paths with mock CP
callbacks (including failed scan, candidate batching/filtering and
SP/FP reads). run-native-bridge executes the real libffi bridge, scan
and software-trap tests on AArch64 Linux. It also maps a generated
NativeArrays.Read procedure into RX memory, rebases its actual packed
OCF signature and array descriptors, and calls it through the direct
CP bridge (result 37), without a C implementation of that procedure. run-native-trap exercises
the address-based bounded hardware wrapper. run-native-loader-source
type-checks the actual prepared Kernel, Loader and Darwin adapter on
the AMD64 bootstrap compiler; it does not execute those objects.
Full native Kernel compilation remains incomplete; the next blocker
is a String16 constant (node class 7, form 17), not x86 inline declarations.
The older Darwin/Mod/port-kernel-source.py is the bootstrap seed and
should not be used instead of prepare-native-loader for the direct port.

### Direct strings

The direct backend now emits SHORTCHAR and CHAR string literals as
word-padded inline data reached by ADR and skipped by B. The data remains
position-independent after OCF loading; it does not change object metadata,
heap descriptors or the collector. Named constants use the same path.
UTF-8 frontend constants of type String16 are decoded into CHAR code units
at compilation time, not by a target runtime.

String assignment (including the explicit array string designator `a$`)
copies through the terminating zero, supports character-width conversion,
checks source and destination extents, and uses BRK 202 if a required
terminator cannot fit or be found. Ordinary whole-array assignment still
copies the complete aggregate. Comparisons walk unsigned character units
lexicographically and check the extents before loading. The bound checks
also apply to open array views. Matching-width literals may be passed to
read-only IN open character arrays, including their terminating zero in
the hidden length. Mutable literal arguments are not accepted.

The regression fixture covers named and empty strings, exact-sized arrays,
mixed-width comparisons, non-ASCII characters, explicit string views and
IN open-array literals. Both standalone and original OCF code paths
execute the fixture. Negative standalone tests check insufficient capacity
and missing terminators. String concatenation, general string-valued
expressions, all conversion combinations (including nested narrowing),
raw/unbounded C strings and string-specific aggregate value parameter
lowering are not yet complete. See the native foreign-call section below
for the next integration stage.


### Fixed-signature native foreign calls

The direct CP backend supports imported fixed-signature [ccall] procedures
with scalar values, scalar VAR/OUT arguments and scalar results (including
64-bit SYSTEM.ADDRESS). It uses the Apple ARM64 register and packed named
stack-argument layout already implemented by DevCPCarm64. Managed pointers,
callback procedure types, aggregate boundary types, foreign data variables
and variadic signatures are not enabled. Use SYSTEM.ADDRESS for passing raw
native addresses without registering them as managed roots.

Library interface modules are compiled to symbol files only; the existing
DevCPE CollectDll/OutUseBlock path emits $library groups, external entry
aliases and original absolute fixup chains for callers. An interface is not
a CP runtime module. Interface symbol files use the current cross-compiler's
AMD64 LP64 frontend format (foreign declarations are not portable OSFs);
they are not ARM64 executable objects. Ordinary CP module symbols remain
portable and their OCF dependencies still must be supplied in the batch.

The prepared Kernel.Platform and Kernel.ThisDllObj now return S.ADDRESS.
StdLoader's corresponding fixup value is wide; procedure imports use the
original library-load path, leaving NIL in the CP module import array.
Foreign non-procedure imports are rejected. Recompile Kernel, StdLoader
and Platform implementations together because the ThisDllObj signature
fingerprint changed. No original Type/Module/Signature field or heap
layout changed and no new OCF record format is introduced.

DarwinPlatformHooks.LoadDll and ThisDllObj delegate to the C OS bridge in
Darwin/arm64/foreign.c. The bridge resolves bounded ASCII CP CHAR names
through dlopen/dlsym; libm and libSystem map to Darwin libSystem.
Library handles are intentionally pinned until process exit, preventing
dangling procedure addresses if callers unload. The registry assumes the
original single-threaded loader; it is not a general concurrent plugin
manager. Explicit library names are otherwise passed to the host loader.
A foreign fingerprint describes the CP declaration: dyld does not expose
a C signature to compare, so the declaration must match the native library.

Regression checks:
- run-ocf-emulated: original $library entry aliases, 64-bit relocations,
  scalar register/VAR passing, packed integer and FP overflow arguments,
  signed narrow results, and refusal of unsupported callback signatures.
  The external targets here are actual AArch64 assembly ABI witnesses.
- run-native-bridge: the real emitted MathOnly routine is rebased and run
  against native AArch64 libm sqrt/frexp under QEMU, not simulated in Python.
- run-foreign-resolver: actual host dlopen/dlsym with positive, repeated,
  absent-library, absent-symbol and invalid-name cases.
- run-native-loader-source: prepared Kernel, StdLoader and hook adapters
  type-check using the AMD64 compiler, not executed as ARM64.

The concrete Darwin Platform still has to install/delegate these hooks and
bootstrap the bridge itself from a statically linked or pre-resolved image.
No physical macOS execution or end-to-end original StdLoader boot is claimed.
Foreign callbacks, procedure values, aggregate and variadic ABI, Darwin
memory/console/startup services, full original Kernel execution, Mach-O
linking and self-hosting remain outstanding.

### Concrete Darwin Platform (stage after native foreign calls)

`Darwin/Mod/DarwinPlatform.cp` implements the prepared original Kernel
Platform methods, installing the existing reflective-call, stack-candidate,
FPU and trap adapters in Setup. It uses the same statically tagged record
bootstrap idiom as LinKernel, without NEW before SetPlatform. Darwin ID 53
is reserved here; Dialog and native GUI integration are still pending.
Multi-cluster allocation is deliberately selected: at least 1 MiB or the
page-rounded request, with an exact-size retry; the original Kernel alone
owns the cluster headers, free lists, roots and collection. No gradual
commit or alternate allocator is introduced.

`Darwin/arm64/platform.c` provides anonymous RW mappings, independent
page-range release/PROT_NONE reservation, RO metadata, RW-to-RX code with
instruction-cache synchronization (sys_icache_invalidate on Darwin),
inclusive read-range queries via mach_vm_region, UTF-16 to UTF-8 console
logging, monotonic milliseconds, local calendar load time, and exit.
The Linux implementations exist for executable tests. The image loader
must protect linked/bootstrap code before entry; StdLoader already
protects the dynamic module before running its body. No RWX mapping is
requested. Hardened-runtime code-signing/JIT policy and Darwin native
execution have not been verified; no permissive fallback is installed.

`bootstrap.c` defines bbcp_bootstrap_symbol(library,symbol) for the initial
image linker/loader's foreign relocations, accepting either the actual
library name or its OCF '$' prefix. All DarwinKernelLib entries resolve
directly to linked bridge functions, before Kernel.SetPlatform and without
dyld lookup. The ordinary foreign resolver also uses this table for
bbcp-kernel; other libraries retain pinned dlopen/dlsym semantics.
The standalone native image loader/linker must still call this resolver
while relocating the initial image, set Kernel.BootInfo or modList,
and initialize Kernel then DarwinPlatform before heap users. The existing
C bootstrap loader is not that native OCF image loader.

Validation: run-native-loader-source checks all four CP modules with the
AMD64 compiler; run-platform checks OS memory, code protection, readability,
time, resolver and termination, and executes an ARM64 code witness under
QEMU when AARCH64_CC is set. Direct OCF compilation of the complete prepared
Kernel still fails at expression class 7, form 17, comp 1 (unsupported
expression type), preventing compilation of its dependent platform
modules; no native Kernel boot or full original GC run is claimed.

### Complete original Kernel: native bootstrap witness

`Check/DarwinArm64/run-native-kernel-build` exports the original Kernel ODC,
applies the existing checked ARM64 source adaptations, then emits processor
13 OCF for Kernel, DarwinPlatformHooks, DarwinPlatform, and NativeHeap. The
cross-compiler still uses AMD64 LP64 symbol encoding (OSF version 12 for
machine-dependent declarations, 0 for portable declarations); those symbols
are cross-compiler inputs, not proof of a native ARM64 frontend.

New direct lowering covers static untagged string pointer literals, bounded
LEN(array$), explicit raw NUL-terminated string views, tagged SYSTEM.TYP,
and frontend-compatible distinct scalar VAR parameter types. The old
frontend inserts an INTEGER conversion around SYSTEM.TYP; address-valued
VAL preserves the actual 64-bit descriptor, and the prepared Kernel makes
this explicit at its recursive allocation sites. The original collector,
metadata layout, and runtime assertions are preserved.

`Check/DarwinArm64/run-native-kernel-boot` additionally runs a fixed-address
AArch64 Linux witness (QEMU on an x86_64 host). It audits the original OCF
section and import relocation chains at addresses above 4 GiB, binds the
real bridge function addresses with bbcp_bootstrap_symbol, maps code RW
then RX, supplies the original BootInfo record, initializes the linked
Module list and calls the actual emitted module bodies in dependency order.
It does not load any alternative heap implementation. NativeHeap verifies
raw string views and the actual dynamic type descriptor, allocates linked
records and an array, calls the original collector while rooted objects
remain live, and checks an unreachable object's finalizer executes once.
The witness then calls original Kernel.UnloadMod and verifies logical
invalidation of the linked test module. It deliberately does not test
physical unmapping of dynamically loaded modules.

These are bootstrap/test tools, not production untrusted OCF readers.
The fixed synthetic segment layout, host-side compilation and explicit
initialization sequence are temporary test support. A production native
image linker, ASLR-compatible relocation, Darwin Mach-O startup and
physical Apple Silicon testing remain necessary. Direct StdLoader
compilation currently fails in LoadMod on an unsupported open-array
parameter. Full compiler self-hosting remains outstanding.

Tested with the released Linux AMD64 2.0-a1 interpreter, Clang/LLD 19.1.7,
libffi 3.4.8 and AArch64 QEMU 10.0.13:
run-direct, run-native-loader-source, run-platform, run-native-kernel-build,
and run-native-kernel-boot. The 32-bit seed cannot execute directly in this
environment; no second-generation AMD64 rebuild is claimed in this stage.


### Original StdLoader and file-backed dynamic native modules

The original prepared StdLoader and the original Files module now emit
processor-13 OCF directly with DevCPVarm64. Value open-array string arguments
take a writable snapshot rather than borrowing read-only inline code literals.
Even an unchanged symbol interface is published to the isolated target tree;
the dependency closure check continues to reject an omitted native module.

DarwinBootFiles is an intentionally read-only bootstrap Files.Directory
implementation. It uses the process working directory as the OCF root,
with the original StdLoader subsystem/Code/name.ocf convention. It provides
locators, open, independent reader positions, byte/bulk reads, length,
file-name construction, idempotent explicit close and finalizer close.
The OS bridge takes bounded UTF-16 paths, validates surrogate pairs,
converts to UTF-8, opens regular files read-only, returns a native scalar
descriptor and size, and uses pread and close. These are native OS calls,
not a second loader or a second heap. Write, rename, delete, directory
enumeration and the general Files backend remain unsupported (explicit
traps, no silent success). There is no filesystem sandbox; use trusted
OCF roots.

The prepared original StdLoader now detects EOF/short bulk reads,
out-of-range signed variable-length integers, and malformed names;
fixup error paths deallocate the partially allocated module instead of
proceeding to protection or initialization. The original object format,
type descriptors, Kernel memory management and assertions are retained.
This does not make the OCF loader a validator/sandbox for hostile code.

`Check/DarwinArm64/run-native-dynamic-loader` builds and executes Kernel,
DarwinPlatformHooks, DarwinPlatform, Files, DarwinBootFiles and StdLoader
in the fixed-address Linux AArch64 bootstrap witness. NativeDep and
NativeDyn are deliberately NOT linked into the bootstrap image. The
original StdLoader reads their OCF files from disk, allocates module
memory, applies original fixup groups, binds CP imports and the built-in
foreign library, applies RO/RX protections and registers/initializes them.
The test verifies result 37, global GC roots, a dynamic finalizer exactly
once, CLOSE, refusal to unload a referenced dependency, physical removal
of code/meta/variable mappings, dependency refcount decrement, and reload
with fresh state. It also rejects missing, truncated, wrong-processor,
malformed-number and damaged-fixup OCF files.

Validation: run-native-dynamic-loader, run-native-kernel-boot, run-direct,
run-native-loader-source, run-platform (host and AArch64), run-ocf-emulated,
run-native-bridge, run-foreign-resolver (restored its original missing
foreign-resolver.c fixture), run-machine, run-native-trap, run, run-backend,
run-runtime and run-modules passed. Linux AMD64 release 2.0-a1 was used as
host compiler; Clang/LLD 19.1.7, QEMU 10.0.13, libffi 3.4.8 and Debian
Unicorn 2.1.1 package. No AMD64 second-generation rebuild or physical
Darwin execution is claimed in this stage.

Next: replace the fixed-address bootstrap witness with an ASLR-compatible
native Mach-O startup/linker; provide the remaining writable Files services
needed by the compiler and GUI, then compile and self-host the system.

### Relocatable native startup and executable launcher

The previous fixed-address witness has now been superseded. The host-side
`Dev/Arm64/link-bootstrap.py` resolves processor-13 OCF chains in dependency
order and emits an image header containing section-relative pointer values,
explicit internal relocation sites and foreign symbol names. Synthetic
addresses are only used in the linker; they are never requested from mmap.
The original Kernel.Module and descriptor layouts and OCF format are unchanged.
Empty OCF sections retain a mapped placeholder so their base pointers remain
valid. The current linker reserves 1 MiB per section (4 MiB per module);
larger sections are rejected. The unused virtual address gaps are PROT_NONE.
This is a trusted build-input linker, not an untrusted OCF parser.

The target-side bootimage.c reserves an OS-selected range, copies the image,
rebases the recorded pointers, binds the closed bootstrap foreign symbol
table, and applies RX protection and instruction-cache synchronization.
It does not leave writable executable pages. The generated ARM64 instructions
come directly from the CP backend. The native-main launcher initializes the
linked modules with the original Kernel.BootInfo and import refcounts, then
loads a requested module using original Kernel.ThisMod and StdLoader.

On the Linux AMD64 cross compiler host:

    export BBCP_AMD64_INTERP=/path/to/run-BlackBoxInterp
    Dev/Arm64/build-native-image /tmp/bbcp-image \
        Check/DarwinArm64/NativeDep.cp Check/DarwinArm64/NativeDyn.cp

Transfer the entire /tmp/bbcp-image tree to the Apple Silicon machine, then
from the same repository revision on macOS with Xcode command-line tools:

    make -C Darwin/arm64 native IMAGE=/path/to/bbcp-image
    file Darwin/arm64/build/bbcp-native
    otool -hv Darwin/arm64/build/bbcp-native
    Darwin/arm64/build/bbcp-native /path/to/bbcp-image NativeDyn

Or run `Check/DarwinArm64/run-native-image /path/to/bbcp-image` for the smoke
test. If necessary configure FFI_CFLAGS and FFI_LIBS for the installed libffi.
This executable uses Apple's system linker to generate a PIE Mach-O launcher
with the CP bootstrap payload embedded as data; it is not yet a standalone CP
Mach-O writer with CP code in the executable's __TEXT segment. The launcher
is intended for ordinary local non-hardened execution; hardened-runtime
signing and executable-memory entitlements have not been tested.

Validation for this stage: run-native-kernel-boot and
run-native-dynamic-loader both passed under AArch64 QEMU, including two
simultaneous image mappings and equality of all rebased internal pointers.
run-native-image also compiled and executed the standalone launcher under
AArch64 QEMU and loaded NativeDyn from disk. This environment lacks the
macOS SDK and physical Apple Silicon, so Mach-O linking and execution remain
unverified. The read-only Files backend is unchanged, as are the remaining
compiler/self-hosting and GUI tasks.

### Writable Files and native compiler primitives

DarwinBootFiles now implements every abstract method of the original Files
interface. File, Reader, Writer, Locator and enumeration records are CP
objects allocated and finalized by the original Kernel. The OS bridge
exposes bounded UTF-16/UTF-8 conversion and POSIX descriptors, not a second
object model. Independent reader/writer positions use pread/pwrite; a new
writer starts at the end of the file, and reuse on the same file preserves
its position. Reads report EOF after consuming any available bytes.
Exclusive files are writable; shared files are read-only, protected by
nonblocking advisory flock. Flush calls fsync.

New files are staged as private same-directory .bbcp-XXXXXX files (missing
parent directories are created). Register flushes and publishes them
atomically with rename. As in LinFiles, ask=TRUE is an error-handling
request, not a confirmation of ordinary writable-file replacement.
The headless implementation returns errors rather than displaying a
retry/cancel dialog; with ask=TRUE it refuses read-only, inaccessible
and nonregular destinations (including symlinks). A successful Register closes the file, matching
LinFiles. Close and FINALIZE remove unregistered staging files; Temp uses
an immediately unlinked temporary file. Delete, Rename, SameFile, FileList
and LocList are implemented. Lists include portable attributes, length,
local modification time, and type for regular files; names are sorted.
OS errors are mapped to the existing portable Files result convention.

Scope: filenames are bounded by Files.Name; lengths and positions by
MAX(INTEGER), and directory paths use the process working directory.
STANDARD: and CUSTOM: refer to that same root for now. There is no
interactive overwrite dialog, layered standard/custom search path,
full LinFiles file-object cache or platform-specific metadata support.
Advisory locks do not prevent external programs from modifying or replacing
files, and rename/delete follow POSIX semantics. The staging file uses
mkstemp permissions (0600); directory fsync for power-loss durability
is not yet implemented. This is not a sandbox for untrusted paths.

DevCPVarm64 now lowers string literals passed to value parameters of fixed
CHAR/SHORTCHAR arrays: it allocates the formal array's full size, zeroes
the copy, copies the literal including NUL with character-width conversion
and releases the temporary argument area on return. This is required by
the original Files.Name and Files.Type signatures. DirectStrings tests
writable copies, zero padding and Unicode.

Run:
    sh Check/DarwinArm64/run-native-files
    sh Check/DarwinArm64/run-native-compiler-parts

The native Files regression checks new/old/read/write, independent
positions, EOF, overwrite and no-replace, UTF-8 filenames, filename
extensions, lock conflicts, metadata, enumeration, rename/delete,
anonymous Temp and GC disposal of an abandoned unregistered file.

The second test directly cross-compiles Utf, DevCPLarm64 and DevCPCarm64
to processor-13 OCF. NativeCompilerParts dynamically loads the two
compiler modules using original StdLoader, allocates the code buffer,
generates and resolves a forward branch, emits the ARM64 instructions
through the original Files interface, and verifies the exact resulting
bytes. Under Linux it executes those generated bytes in a freestanding
AArch64 program, returning 37. This is a native code-generator component
witness, not yet native frontend compilation or second-generation
self-hosting.

Verification: run-native-files, run-native-compiler-parts,
run-native-dynamic-loader, run-native-kernel-boot, run-native-image,
run-direct and run-platform all passed with the AMD64 2.0-a1 host
compiler, Clang/LLD 19.1.7, QEMU 10.0.13 and libffi 3.4.8.
No physical Apple Silicon execution or direct Mach-O writer is claimed.

### Native headless frontend and original OCF writer

`prepare-native-frontend` exports the actual repository ODC sources with the
AMD64 seed and applies explicit text transformations without modifying those
ODC files. It prepares:
- original Librarian with its filename construction routed through Files;
- DevCPM with plain UTF-8 Files input, numbered diagnostics and noninteractive
  output registration, preserving symbol/object writing and CRC algorithms;
- original DevCPT, DevCPB and DevCPP unchanged;
- DevCPS with the original portable Math.IntPower and Strings.IsAlpha/IsIdent
  extracted into separately named DevScannerMath/DevScannerChars modules,
  and scalar memory overlay/explicit wrapping for hexadecimal literals;
- DevCPEarm64 derived by make-cpe from the original CPE, with compiler
  date/time supplied by the OS bridge, scalar bit extraction for constants,
  and no dependency on the x86 unwind writer.

DevCompilerLog and DevCompilerDates are small CP adapters. They are not
replacement StdLog or Dates implementations. Source input is bounded to
less than 16 MiB, plain UTF-8 without embedded NUL, with LF accepted as a
line break; ODC/editor input and marker rendering are not provided by this
headless path. Invalid UTF-8 is reported; truncated or NUL source fails
assertions. Explicit modular shifts replace the original CRC arithmetic
that relied on unchecked signed overflow. Serialized byte/halfword
conversion explicitly retains low bits, rather than globally disabling
overflow or range checks.

DevCPVarm64 now supports CAP using the frontend's bit-5-clear semantics
and fixed-character-array IN parameters (including the frontend's buffered
@str designator). Object-mode globals support up to 16 MiB with a 65,536
entry root audit table; the standalone frame limit remains 30,000 bytes.
The bootstrap image linker still has its separate per-section size limit;
these compiler modules are loaded dynamically through original StdLoader.

Run:
    sh Check/DarwinArm64/run-native-frontend

The test cross-compiles the frontend dependencies and OCF writer to
processor-13 OCF and then runs them under original Kernel and StdLoader.
It parses a source file containing an imported Files symbol interface,
integer, real and hexadecimal constants, and a procedure returning a
constant. It emits a symbol file that is byte-for-byte identical to the
AMD64-hosted cross-compiler's oracle, writes a native OCF, loads that OCF
and calls its exported Answer procedure (result 37). The native parser
then imports the native-generated symbol file in a second source, computes
42 and checks that invalid input produces a compiler diagnostic. Another
process independently initializes the generated module. The host-generated
OCF oracle is deleted before native execution so the test cannot load it
by accident.

The test's small AST-to-instruction witness is deliberately restricted to
an empty module body and one constant-return procedure. It is NOT a general
CPV replacement. The complete DevCPVarm64 is still hosted: its remaining
dependencies include AMD64 TypeSize/Allocate, ContainsIPtrs and the host
DevCPE constant extraction and editor-facing source/diagnostic path.
Extract the architecture-neutral LP64 layout/allocation routines and
integrate the native headless compiler before attempting general native
OCF generation or second-generation self-hosting. Broader frontend
language and writer cases still need regression coverage.

Verification: run-native-frontend, run-direct, run-native-files,
run-native-compiler-parts, run-native-kernel-boot, run-native-dynamic-loader,
run-native-image and run-platform all passed under AArch64 QEMU using
the AMD64 2.0-a1 seed, Clang/LLD 19.1.7, QEMU 10.0.13 and libffi 3.4.8.
No physical Apple Silicon or direct Mach-O writer verification is claimed.

### Native direct compiler and backend regeneration

`CPLP64.cp` contains the extracted LP64 type sizing, method numbering,
symbol allocation and interface-pointer traversal. The direct ARM64
backend no longer imports DevCPVamd64, DevCPCamd64 or the host DevCPE.
The hosted path keeps the original editor source adapter; the prepared
headless path uses Files and DevCompilerLog. Both use the same actual
lowering code. The original AMD64 ODC modules are unchanged; COM and
guarded procedure support are not implemented by this extracted allocator.

Run `sh Check/DarwinArm64/run-native-compiler` from the root. The cross
compiler prepares a processor-13 backend and its dependency closure; on
AArch64 the backend recompiles its own complete prepared source. A fresh
launcher then loads the regenerated OCF and translates Parsed, NativeDep
and NativeDyn from source without their prebuilt objects or symbols.
The test verifies the native result (37), including dynamic loading and
GC, and compares all generated OSFs with the cross-compiler oracle.
The LP64 frontend still selects the legacy symbol dialect 12 for
compatibility with imported symbol files; emitted OCFs are processor 13.
AST opcode comparisons use equality rather than SET membership when
opcodes can fall outside 0..31, preserving checked SET operations in user
code. Physical Apple Silicon and regeneration of every compiler module
remain separate milestones.

### Complete headless compiler self-hosting

With the AMD64 interpreter and AArch64 execution tools configured, run:

```sh
Check/DarwinArm64/run-native-self-host
```

The cross compiler creates a processor-13 bootstrap image. In two
successive, separate AArch64 processes the headless compiler regenerates
CPM, CPT, CPS, CPB, CPP, CPLP64, CPEarm64, CPLarm64, CPCarm64 and
CPVarm64. Every pass validates the rewritten OCF's processor and module
name, requires all ten outputs to have been replaced, rejects compiler
diagnostics, and compares all ten OSFs byte-for-byte with the oracle.
The final process removes the cross-generated witness objects/symbols
from consideration, compiles Parsed, NativeDep and NativeDyn from
source, executes them and checks the results and symbols.

Small widened integer constants use their exact integer component
directly instead of the floating-point split-word path; this fixes the
division-by-zero trap observed in the regenerated instruction encoder.

Set `BBCP_SELF_HOST_KEEP=1` to keep the temporary image, source and
logs for debugging. Verified under QEMU AArch64 on Linux with the
AMD64 release interpreter, Clang/LLD 19 and QEMU 10.0.13.
The headless adaptations and bootstrap Kernel/platform/loader remain
in use; GUI self-hosting and physical Apple Silicon verification are
separate milestones.

### Native regeneration of the complete headless runtime

```sh
BBCP_SELF_HOST_KEEP=1 Check/DarwinArm64/run-native-self-host --system
```

After the two compiler passes, the regenerated compiler translates
Kernel, DarwinPlatformHooks, DarwinPlatform, Files, DarwinBootFiles,
StdLoader, Utf, Librarian, DevCompilerLog, DevScannerMath,
DevScannerChars and DevCompilerDates; it also regenerates the
DarwinKernelLib foreign interface. All twelve OCFs must be newly
written and all thirteen OSFs must match the cross compiler oracle.
The bootstrap linker then reconstructs image.h from the new Kernel,
platform, Files and Loader objects. Fresh execution checks the writable
Files implementation and compiles and executes three application
modules under the regenerated Kernel and compiler support modules.
On Linux the existing loader suite additionally verifies independent
rebasing, GC, finalization, reference counts, memory release, unload,
reload and malformed OCF rejection using that regenerated runtime.

The retained image directory can be transferred to an Apple Silicon
Mac and tested from a checkout containing this patch:

```sh
Check/DarwinArm64/run-native-image /absolute/path/to/image NativeFiles
Check/DarwinArm64/run-native-image /absolute/path/to/image NativeCompiler
```

Verified under Linux/AArch64 QEMU. The launcher still uses the host
C OS/ABI bridge and the bootstrap linker is still Python. The image
is a headless runtime; this is not a full GUI or direct Mach-O linker,
and no physical Darwin execution has yet been performed.

### Direct signed ARM64 Mach-O executables (standalone)

`DevCPMachO.cp` is a Component Pascal executable writer. In the native
headless compiler, `DevCPVarm64.CompileStandalone` returns the resolved
position-independent instruction buffer from the existing standalone
backend, including module initialization, a call to exported
`Main*(): INTEGER`, CLOSE and return of the result. The writer exposes:

```oberon
PROCEDURE Compile*(sourceName, outputName: Files.Name): BOOLEAN;
```

It writes Mach-O directly through Files, with a 16 KiB-aligned __TEXT,
__PAGEZERO, __LINKEDIT, LC_MAIN, macOS 11 deployment target, libSystem
dependency, symbol table, and embedded ad-hoc SHA-256 CodeDirectory
(4 KiB signature slots). It uses no Clang, Apple linker or signing tool
to generate the output file. The existing host bridge is still needed
to launch the CP compiler itself. The initial scope is a standalone
import-free module with a Main returning INTEGER, no heap runtime and
no unresolved external relocations. Imports, dynamic allocation,
unsealed or externally relocated code are rejected, not silently
linked. The writer limits text code to the existing 1 MiB backend
capacity.

```sh
BBCP_MACHO_KEEP=1 Check/DarwinArm64/run-native-macho
# Or rebuild the complete system and generate its executable fixtures:
BBCP_SELF_HOST_KEEP=1 Check/DarwinArm64/run-native-self-host --system
```

The test regenerates DevCPMachO on AArch64 and restarts before writing
DirectSmoke.macho, DirectCompound.macho and DirectStrings.macho. It
audits load commands, independently computes each SHA-256 signature
slot, and executes the actual LC_MAIN code at two virtual addresses
with Unicorn to verify result 37, SP and the callee-saved registers.
It also rejects imported modules and unresolved instructions. On macOS,
after transferring the retained image or fixture files, execute:

```sh
chmod +x DirectSmoke.macho
codesign --verify --strict --verbose DirectSmoke.macho
./DirectSmoke.macho
echo $?  # expected 37
```

The executable bit is set separately because original Files.Register
does not expose POSIX file mode. Linux verification checks generated
bytes and code, not the Apple kernel/dyld acceptance path. See the
linked image writer below for the multi-module path.

### Native multi-module OCF static linker

`DevCPLinkArm64.cp` resolves processor-13 OCF modules, using the original
Kernel descriptor/export layout and dependency-ordered modules. It
decodes signed-number fixup chains, resolves allocation sites,
private/anonymous and exported type references, procedure and global
variable references and fingerprint-checked imports. All absolute
internal pointers become image-relative offsets; foreign references
remain named zero-valued slots to bind at startup. It generates the
existing relocatable `image.h` format through Files, without Python.

The sealed image API is independent of C header serialization:

- `New`, `Add` (dependency-ordered OCF paths), `Seal`
- `SegmentCount`, `SegmentInfo`, `ReadSegment`
- `ExportOffset`, `NextFixup` (internal rebases and foreign bindings)
- `WriteHeader` (compatibility with the existing host launcher)

The linker is currently a bounded, little-endian LP64 bootstrap linker
(up to 64 modules, one MiB per section); malformed objects assert
before an output header is registered. Only the existing
`$bbcp-kernel` foreign interface is accepted; symbol names are
resolved by the launcher for WriteHeader or by dyld for WriteImage.

```sh
BBCP_LINK_KEEP=1 Check/DarwinArm64/run-native-static-link
```

The test uses `Check/bbcp-arm64-native-macho-image.tar.gz` by default,
or accepts a path to that archive. It compiles the linker and its
drivers using the native compiler, compares six-module runtime and
24-module full-system images byte-for-byte against the independent
Python oracle, rejects seven malformed OCF variants, and reboots the
full image with all 24 linked OCFs absent. The embedded compiler
compiles fresh application OCFs and the embedded Mach-O writer emits
three signed standalone executables, independently audited and
executed at two slides. The restored OCFs in the retained
`linked-image/` allow later native relinking. The embedded linker then reproduces
its entire 24-module image byte-for-byte.

`run-native-self-host --system` also now regenerates the CP linker and
uses the CP-linked image to reboot the native-regenerated runtime.
Python remains the seed linker and verification oracle. The
OS/ABI C bridge and C launcher still support the relocatable header
path. The direct executable path below needs only the shared bridge.

### Direct linked ARM64 Mach-O images

`DevCPMachO.WriteImage(im, fileName)` consumes the sealed
`DevCPLinkArm64.Image` directly. It compacts the four sections per
module into RX __TEXT and RW __DATA, translating every section-relative
image offset through the layout map. The OCF and Kernel ABI are unchanged.
For each absolute pointer literal in code, it verifies the canonical
LDR/B/quad sequence and replaces it in place with ADRP/LDR/NOP/NOP
targeting a new eight-byte slot in __DATA. This preserves local branch
offsets and avoids writable executable pages and dyld text relocations.
Both metadata and new pointer slots receive ordinary LC_DYLD_INFO_ONLY
pointer rebase or bind opcodes, using dylib ordinal 2 for
`@loader_path/libbbcp-kernel.dylib`. The writer emits all segment and
section commands, LC_MAIN, linkedit, and ad-hoc signature itself.

The initial module list, init bits, and import reference counts are
prepared in the original Kernel.Module records exactly as in native-main.c.
A static original BootInfo (no argv yet) is attached to Kernel.bootInfo.
LC_MAIN preserves its caller's frame and calls each module body in
dependency order. It returns zero after the last body. For now the
application/command to run is selected by the modules included at link time;
a general argc/argv dispatcher and CLOSE/termination policy remain future
work. Only the existing bbcp-kernel foreign interface is supported.
The C bridge is linked separately once, not used to generate the executable.

```sh
BBCP_LINK_KEEP=1 Check/DarwinArm64/run-native-linked-macho
```

This builds the linker, writer and linking command using the supplied
native compiler, links the 24 runtime/compiler modules and NativeCompiler
witness, audits the Mach-O and all signature slots, removes all 25 OCFs
from the execution copy, and executes the linked compiler to regenerate
and execute three application modules. On Linux it applies the decoded
dyld streams and runs the actual Mach-O entry under AArch64 at two
independent slides; that is not a claim of Darwin kernel/dyld acceptance.

On Apple Silicon, transfer the retained image directory, build the shared
bridge once, and run the generated executable from the image directory:

```sh
make -C Darwin/arm64 kernel-shared BUILD=/absolute/path/to/macho-image
cd /absolute/path/to/macho-image
chmod +x bbcp-linked.macho
codesign --verify --strict --verbose bbcp-linked.macho
./bbcp-linked.macho
```

The executable runs the NativeCompiler witness and returns zero if the
three translations and application assertions pass. Physical Apple
Silicon execution remains to be verified.

### Command-line compiler and second-generation direct Mach-O

The new `DevCPCommand` module supplies the typed entry
`Run*(argc: INTEGER; argv: LONGINT): INTEGER` for
`DevCPMachO.WriteCommandImage(im, fileName, "DevCPCommand")`.
The entry stub preserves the native C argument registers across all
statically linked module initializers and calls this CP procedure.
The old `WriteImage` witness entry remains unchanged. The command startup now also writes argc and the raw C argv vector into
the original untagged Kernel.BootInfo record before module initialization
(argv at byte 8, argc at byte 16). The native LinEnv adapter explicitly
reads the raw pointer array and copies NUL-terminated bytes into managed
arrays before calling Utf; no managed-array descriptor is assumed.

The headless executable accepts:

```sh
./bbcp-generation2.macho compile Parsed.cp NativeDep.cp NativeDyn.cp
./bbcp-generation2.macho NativeCompiler
./bbcp-generation2.macho NativeCommandWitness Test
./bbcp-generation2.macho NativeLinkCommand Link
```

The working directory is the image/OCF root. Module names and exported
command names must be CP identifiers. Arguments are bounded ASCII
strings (up to 255 characters); Unicode paths and application argument
forwarding are not implemented. The compiler's checked entry returns
failure on parse, type, code generation or object/symbol publication
errors. The dispatcher uses the original Kernel loader and command
signature check; every normal invocation exits through Kernel.Quit,
which runs the original module terminators and finalizers. Usage errors
return 2, missing modules/commands and failed compilations return 1.

`Check/DarwinArm64/run-native-command-macho` bootstraps the new CLI
using the preceding direct-static Mach-O image archive and the old
native launcher (once). All subsequent compilation/relinking is done by
the actual directly linked executable code. It deletes the 25 linked
OCF files, regenerates the 25 runtime/compiler modules, the foreign
interface and the link command, compares all 25 regenerated OSFs to
their prior bytes, and then generates a second-generation Mach-O.
It removes the 25 OCFs again before testing that executable's compiler,
dynamic module loading, command dispatch, error statuses and CLOSE.
The regenerated OCFs are restored after successful testing for future
relinking.

```sh
BBCP_LINK_KEEP=1 Check/DarwinArm64/run-native-command-macho
```

On Linux this runs the actual entry code at independent mappings after
applying the audited dyld streams, with real argc and argv. On macOS
it calls the real executable directly, using the separately built
`libbbcp-kernel.dylib`. Physical Darwin/dyld verification is still
required. The initial CP command driver links the fixed headless
system module set; general user-defined link manifests remain future
work.

### Native GTK2 bootstrap (first GUI integration stage)

The directly linked compiler can now compile a module-level `[ccall]`
callback and take its address using SYSTEM.ADR. The supported subset
is deliberately restricted to void callbacks with at most eight
64-bit integer/address value parameters. These occupy the same x0–x7
registers in both the CP and platform calling conventions. Nested,
stack-argument, aggregate, non-void and narrower signatures remain
rejected. This does not add arbitrary foreign procedure-value calls.

`DarwinGtk2Native` and `DarwinGObjectNative` are minimal foreign
interfaces with opaque LP64 handles. `DarwinGuiNative.Run` creates a
window and button on the process main thread, connects native CP
callbacks and runs GTK's event loop. Closing the window or clicking
Close destroys it and exits the loop before Kernel.Quit. Failed
display initialization returns process status 1. The existing
temporary C launcher and its module format are not used.

On macOS, using the retained GUI image archive:

    tar xzf bbcp-arm64-native-gui-image.tar.gz
    export BBCP_GTK2_LIBRARY=/absolute/path/to/libgtk-quartz-2.0.0.dylib
    export BBCP_GOBJECT_LIBRARY=/absolute/path/to/libgobject-2.0.0.dylib
    Check/DarwinArm64/run-native-gui "$PWD/gui-image"

Set the two paths to the actual installed ARM64 GTK2/GObject libraries.
The default names are the Quartz GTK2 and GObject dylibs; Linux uses
libgtk-x11-2.0.so.0 and libgobject-2.0.so.0. No installation location is
assumed. The test builds the existing shared kernel bridge on Darwin,
verifies the Mach-O signature, compiles the CP interfaces and GUI
command, then launches the window. Close it to finish the test.

On Linux, the same script uses an ARM64 shared-library ABI fixture,
not a GTK implementation. It exercises real dlopen/dlsym through the
original loader, verifies argument values and the native callbacks
through the emitted machine instructions, rejects an unsupported
callback signature, and tests display initialization failure. Neither
physical Darwin operation nor GTK rendering is established by this
fixture. The original BlackBox Ports, Windows, Views, Stores, Text
and editor integration are still outstanding.

### Original BlackBox foundation

The directly linked ARM64 compiler now compiles the original `Dates`,
`Fonts`, `Log`, `Ports` and `Services` modules. Four sources are
unchanged; only Services has three explicit address-valued conversions
of SYSTEM.TYP to avoid the existing LP64 frontend's INTEGER type for
that intrinsic. The original ODCs remain authoritative.
`Dev/Arm64/export-foundation.py` is a read-only build-time extractor
for these five original text documents, not a substitute document
loader or a second implementation of the foundation.

The backend now accepts SYSTEM.THISRECORD only at a tagged reference
formal with two explicit 64-bit operands; it emits the actual address
and tag as consecutive ABI arguments, not a managed heap object.
The original type descriptor and garbage collector remain unchanged.

Darwin's CP trap adapter now additionally recognizes code registered
by the original loader's RX protection operation on the CP thread.
Registration is revoked on successful unmap or loss of execute
protection (partial overlap conservatively revokes the whole range).
The signal handler reads lock-free published ranges and reports after
unwinding; foreign code and revoked ranges are not made recoverable.
The low-level bounded C entry remains bounded. The explicitly supplied
entry range is still supported; other statically linked modules are
not yet registered, and the full general static-image trap policy
remains outstanding. No new foreign symbols are required.

The regression installs a test trap viewer via the original Kernel
hook (otherwise the existing headless policy terminates on a trap).
It tests Services.Action scheduling, record reflection, successful
TryRec, a cross-module assertion trap and subsequent successful TryRec.
It also verifies calendar operations, inherited Font method dispatch,
GC preservation and original Ports.Frame coordinate transformations,
including the value-array snapshot in DrawPath. The drawing sink is
test-only, not a GTK renderer.

```sh
tar xzf bbcp-arm64-native-foundation-image.tar.gz
Check/DarwinArm64/run-native-foundation "$PWD/foundation-image"
```

The supplied image contains the relinked native compiler and original
foundation OCFs and OSFs. No physical macOS execution is claimed.
Stores, Models, Views and the actual GTK2 platform remain to be ported;
Math's x87 dependencies, Strings and Dialog are next prerequisites.

## Native document foundation

Starting with the native foundation image, run:

```sh
tar xzf Check/bbcp-arm64-native-foundation-image.tar.gz
Check/DarwinArm64/run-native-document-foundation foundation-image
```

On non-root Debian, first run the dependency installer and source
`$HOME/bbcp-deps/env.sh`. The document witness uses the dynamic cross
mapper so that the native OCF loader resolves real AArch64 libm symbols.
The Linux test exercises the already signed Mach-O command compiler at
two separate mappings; it does not execute the Mach-O through real dyld.

The native compiler compiles DarwinMathLib, Math, the original Strings
source, the original Dialog source with a small checked export adapter,
and NativeDocumentFoundation. The original x87 Math is replaced by CP
wrappers around libm with explicit Kernel trap 143 for invalid domains.
The original Power/Real numbered assertions, signed zeros, infinity,
subnormal decomposition and explicit NaN encoding are retained. libm
does not promise bit-for-bit x87 rounding on every transcendental input.
Compiler-wide floating-point exception support is separate work.

Dialog's concatenation adapter produces a GC-owned exact-length character
array, and explicitly scans untagged string pointers to their terminator.
The regression exercises original ODC resource files, module-specific
resource names, resource lookup after collection, list and tree operations,
integer/real conversions and a caught Math domain trap. It does not yet
exercise all Dialog hooks, localization merges or rendering.

The next original module probe is Stores (then Sequencers and Models).
The native backend currently reports `unsupported designator` in
`Stores.WriteReal`, which uses `SYSTEM.VAL` to reinterpret a scalar REAL
as an eight-byte array. General aggregate reinterpretation and the reverse
read-side operation must preserve the original serialized representation.

## Native stores and models

```sh
tar xzf Check/bbcp-arm64-native-document-foundation-image.tar.gz
Check/DarwinArm64/run-native-stores document-foundation-image
```

This stage regenerates the native backend using the preceding direct
command compiler, compares its unchanged OSF, relinks the Mach-O inside
the native compiler, audits its dyld streams/signature, and restarts it.
The new backend compiles Stores, Sequencers, Models and NativeStores.
Stores' single runtime string concatenation in its type-name mapping path
is adapted at export to a GC-owned NUL-terminated temporary. Its binary
serialization procedures are unchanged, as are the original ODC sources.
Sequencers and Models are unmodified text exports.

Same-sized byte-array SYSTEM.VAL in scalar-expression and aggregate-assignment
contexts emits bit-exact loads and stores, including FP register loads/stores.
The new paths reject unequal sizes and nonnumeric/nonset scalar types;
general aggregate rvalues are not supported.

NativeStores checks raw little-endian file bytes and readback of REAL,
SHORTREAL, INTEGER, LONGINT and SET, including NaN and negative zero.
It writes and reads a cyclic graph of model-derived Stores, checks repeated
references and domains, clones the graph, dispatches a model operation,
and repeats identity checks after garbage collection. NativeCastReject
must fail to compile a mismatched REAL-to-four-byte-array cast.
The previous Math/Strings/Dialog regression also passes with the new
embedded backend. These are Linux/AArch64 QEMU results, not a macOS run.

The next native document dependencies are Meta, Converters and Views.
Meta currently fails at PutSStringVal with unsupported array length:
it copies into an untagged array after checking its explicit LenOf bound.
The native backend must not synthesize a heap header for this raw pointer.

### Original editor integer arithmetic mode

The AMD64 BlackBox editor defaults to optional arithmetic overflow and
narrowing checks off (`+` enables them). ARM64 now follows that convention
for editor compilation, without disabling index, pointer, allocation, or
other safety checks. Headless `bbcp compile` remains strict;
`DevCPVarm64.CompileOCFOptions` with `editorOptions` selects the editor's
modular integer arithmetic and low-bit narrowing semantics. Floating-point range, invalid shift counts,
division and other safety checks are unchanged. Recompile O7 (BlackBox 2
Files2 variant) and its dependents with the patched compiler. The optional
`Check/DarwinArm64/run-native-o7` regression accepts a relinked image and an
external O7.zip archive; it tests the real CRC16 compiler command and both
arithmetic modes.
