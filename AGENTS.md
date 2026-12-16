# BBCP agent working instructions

## Scope and architecture

- This repository is BlackBox Component Pascal (BBCP). Work on the `64bit`
  branch for the native AMD64 and Apple Silicon ports unless the user requests
  another branch. Do not revert or overwrite unrelated user changes.
- Prefer Component Pascal for the compiler, Kernel and platform-independent
  code. Limit assembly and C to instruction generation, target-specific OS/ABI
  interfaces and bootstrap/test support where necessary.
- The original 64-bit `Kernel.Type`, `Kernel.Module`, `Kernel.Signature` and
  heap-block representations are the canonical target ABI. Apple ARM64
  machine calling conventions are a separate concern. Do not design a second
  object model for the permanent ARM64 compiler.
- `Dev/Arm64/Arm64C.cp` is a temporary cross-compilation/bootstrap backend
  and executable semantic reference, not the permanent ARM64 backend.
  The permanent backend should generate AArch64 instructions directly using
  the existing Component Pascal frontend, symbols, metadata conventions and
  object-file infrastructure. Do not introduce a mandatory C compiler into
  the finished self-hosting system.
- Use the existing 64-bit Kernel mark/sweep collector and finalizer scheme
  as the target. Do not replace it with another collector, disable runtime
  checks, or weaken assertions to get a test to pass.

## Canonical 64-bit ABI invariants

Consult `System/Mod64/Kernel.odc` and `Dev/Mod/CPE.odc` (not just existing
temporary C structs) when changing metadata. For the currently selected
64-bit layout:
- A record's descriptor address is stored at object address minus 8 bytes.
  Low tag bits 0 and 1 are used by GC for marking and array discrimination.
- Descriptor prefix: size at 0, module at 8, id at 16, base array at 24,
  fields at 152, pointer offsets at 160. Size and offsets are 32-bit;
  addresses and method slots are 64-bit.
- Method slot n is at descriptor address - 8*(n+1). Slot zero is reserved
  for FINALIZE; inherited slots keep their numbering. A terminator marker
  of all ones precedes the method table.
- Base descriptors are indexed by extension level, including the type
  itself. Preserve hidden pointer offsets imported through symbol files,
  nested fixed arrays, the negative pointer-map terminator, and the
  separate interface-pointer list terminator.
- Original NewBlock rounds (size + 23) DIV 16 * 16 with a 32-byte minimum.
  NewArr returns the address of its last/actual/first header, followed by
  32-bit dimension lengths and contiguous data; distinguish that heap
  representation from temporary open-array call argument views.
- Never hand a bootstrap calloc/Boehm object to the original collector
  merely because its byte layout matches: cluster ownership, global roots,
  finalization and module lifetime must also be registered. Keep module
  descriptors/methods resident while live objects or finalizers refer to them.
- Bump executable/module ABI versions when metadata or callable procedure
  layouts change; reject incompatible images instead of binding them.

## Testing and delivery

- Install the host test dependencies before running the ARM64 suites. On
  Debian/Ubuntu use `apt-get install clang lld llvm libffi-dev pkg-config
  qemu-user python3-unicorn` (with administrator privileges if needed); on macOS use the
  Apple command-line tools and install libffi/pkg-config if not provided.
  Clang must support both arm64-apple-macos and aarch64-linux-gnu; LLD
  links the freestanding Linux test and llvm-objcopy extracts code bytes.
  The native trap test additionally requires an AArch64 Linux compiler,
  target libc/sysroot and matching target libffi headers/libraries.
  Run `Check/DarwinArm64/run-native-bridge` as well for the direct CP
  reflective ABI and native stack-root enumeration. Run
  `Check/DarwinArm64/run-foreign-resolver` for host library resolution;
  the OCF suite also checks actual AArch64 foreign ABI witnesses.
  Run `Check/DarwinArm64/run-platform` for the concrete OS bridge and
  bootstrap resolver (including an AArch64 Linux run if AARCH64_CC is set).
- For fresh non-root Debian 13 or Ubuntu 26.04 amd64 workspaces, run
  `sh Check/DarwinArm64/install-debian-deps` to restore the host tools
  and AArch64 Linux target sysroot. The script selects signed distribution APT
  package indexes without modifying system packages. Ubuntu 26.04 uses
  LLVM 21 and GCC 15 cross libraries; Debian 13 uses LLVM 19 and GCC 14. Source the generated
  environment before all tests; it sets AARCH64_CC to a Clang/LLD wrapper
  that links the target libc and libffi statically, not host libraries.
- In the non-root Debian workspace, the packages were downloaded using
  a user-local APT state and extracted under `$HOME/bbcp-deps/root`.
  Source `$HOME/bbcp-deps/env.sh` before tests to activate PATH,
  LD_LIBRARY_PATH, CPATH, LIBRARY_PATH and PKG_CONFIG_PATH. Verified
  Clang/LLVM/LLD 19.1.7, libffi 3.4.8 and QEMU 10.0.13; do not confuse
  the host libffi headers with an AArch64 target sysroot.
- Run `Check/DarwinArm64/run-native-kernel-build` and
  `Check/DarwinArm64/run-native-kernel-boot` for complete prepared Kernel
  OCF emission, LP64 bootstrap relocation, and real AArch64 allocation,
  collection, finalization and linked-module logical unload. The latter
  is a Linux/QEMU witness, not a production Mach-O loader.
- Run `Check/DarwinArm64/run-native-dynamic-loader` for real file-backed
  processor-13 OCF loading through original Files/StdLoader/Kernel,
  dependency references, foreign calls, GC/finalization, CLOSE, physical
  code/meta/data release, reload and malformed-object rejection.
- Preserve the original ODC files and their variants. A source conversion
  script or text export must be clearly distinguished from an ODC that has
  been compiled.
- Build the existing native amd64 compiler with `./build-linux-amd64`;
  the second generation must rebuild using the newly generated compiler.
- Exercise `Check/DarwinArm64/run`, `run-modules`, `run-backend` and
  `run-runtime` where tools are available. Include positive and negative
  cases for pointers, arrays, method dispatch, private fields, descriptor
  bytes, range/type/bounds checks and module unload. Use real ARM64 execution
  (QEMU is useful for instruction/ABI checks) and compile Mach-O where
  possible. Do not claim native Darwin execution from Linux/QEMU results.
- For direct code generation, verify emitted instruction encodings, branch
  range/relocations, stack alignment, integer and floating-point ABI,
  register preservation, and GC roots across calls. Run both static and
  dynamic module tests before attempting self-hosting.
- Keep `Check/bbcp-apple-silicon-tests.md` current in every ARM64 porting
  stage. For new or changed checks, include complete commands (including
  rebuild flags), required seed archives or setup, expected results and
  any pending physical Apple Silicon verification.
- Deliver each porting stage as a mail-format patch generated with
  `git format-patch`, and verify it applies with `git am` on the intended
  base. Report test status, including QEMU results and outstanding blockers.
  Do not push changes to a remote unless asked.

- The bootstrap linker is now `Dev/Arm64/link-bootstrap.py`; no target
  address is fixed. Run `Check/DarwinArm64/run-native-image` for the
  standalone launcher, or pass the cross-built image directory on macOS.
  The Kernel boot and dynamic-loader tests also verify two independent
  mappings of the same relocated image. Distinguish the system-linked
  Mach-O launcher from a future direct CP Mach-O writer.

- Run `sh Check/DarwinArm64/run-native-files` for the writable
  original Files interface, including abandonment/finalization and UTF-8
  paths. Run `sh Check/DarwinArm64/run-native-compiler-parts` to directly
  compile and run DevCPLarm64/DevCPCarm64, write generated instruction
  words using Files, and execute those words under AArch64/QEMU.

- Run `sh Check/DarwinArm64/run-native-frontend` for the prepared original
  native frontend and object writer. It compares the native-generated OSF
  byte-for-byte with the AMD64-hosted oracle, reimports it, loads the
  native-generated OCF and calls a constant-return procedure. This is a
  deliberately narrow AST lowering witness; do not claim general native
  DevCPVarm64 compilation or self-hosting yet. Preserve original ODC
  sources and keep headless adapters distinct from GUI/runtime modules.

- Run `Check/DarwinArm64/run-native-compiler` for the full headless
  DevCPVarm64 path. It recompiles its own backend on AArch64 and restarts
  with the new OCF; that backend compiles three fresh modules, including
  imported symbols, heap allocation and finalization metadata, and verifies
  their execution and byte-identical OSF output. The frontend still uses
  the existing LP64 symbol dialect (12); object code is processor 13.
  DevCPLP64 owns the portable layout, symbol allocation and interface
  pointer analysis; preserve its canonical ABI and reject COM/guarded
  paths rather than inventing a Darwin replacement. This is a second
  generation of CPV, not yet a rebuild of the entire compiler/system.

- Run `Check/DarwinArm64/run-native-self-host` for complete regeneration
  of the ten headless compiler modules. Two fresh AArch64 processes
  rewrite every compiler OCF and compare the OSFs to the cross-compiler
  oracle. A third process compiles and executes new application modules
  with the second regenerated compiler. This verifies compiler
  self-hosting under Linux/AArch64 (QEMU on amd64), not regeneration of
  the Kernel, host adapters, GUI or direct native Mach-O generation.

- Run `Check/DarwinArm64/run-native-self-host --system` to regenerate
  the six bootstrap modules, six compiler support modules and foreign
  interface symbols after the two compiler passes. It relinks
  `image.h` from the native OCFs and runs fresh compiler, Files, and
  (on Linux) full loader/GC regressions on the regenerated image.
  `BBCP_SELF_HOST_KEEP=1` retains an image suitable for transfer to
  Apple Silicon; the host C launcher and Python bootstrap linker
  remain build-time dependencies, not the generated CP compiler.

- Run `Check/DarwinArm64/run-native-macho` to test direct Mach-O generation
  and native recompilation of DevCPMachO; the full
  `run-native-self-host --system` test also exercises the writer after
  regenerating the runtime. The writer consumes sealed standalone PIC
  code and emits an arm64 PIE with LC_MAIN, libSystem, and an embedded
  SHA-256 ad-hoc CodeDirectory. Verify all signature slots independently
  and execute the entry at two slides. This is not yet a multi-module
  OCF-to-Mach-O linker or physical macOS verification.
- Implicit numeric widening in the CP frontend is not always represented
  by conv nodes. Preserve the type/register-class conversion for nonconstant
  assignments, actual value parameters and return expressions (including
  integer to REAL/SHORTREAL and SHORTREAL to REAL). Do not fix compiler
  constant folding by weakening language arithmetic or assertion checks.

- Run `Check/DarwinArm64/run-native-static-link` with the supplied
  native Mach-O image archive. It compiles DevCPLinkArm64 and the link
  commands entirely within the native compiler, compares six- and
  24-module image headers against the Python oracle, rejects malformed
  OCFs, and boots the statically linked compiler without the 24 OCF
  files. The `run-native-self-host --system` path also regenerates the
  CP linker and uses its output to restart the regenerated runtime.
  Keep original LP64 symbol fingerprints, relocation chains, import
  counts, metadata and foreign-bind names; never bake host addresses
  into the serialized image. The sealed image API exposes segments,
  offsets and fixups for a future direct Mach-O backend. The initial
  cross-bootstrap and test oracle still use Python; the C launcher
  still maps the image and supplies the platform/foreign bindings.


- Run `Check/DarwinArm64/run-native-linked-macho` against the earlier
  native Mach-O seed archive. DevCPMachO.WriteImage consumes the sealed
  static linker API, rewrites canonical code literals into ADRP/LDR
  references to writable data slots, emits dyld rebases/binds and native
  startup, and signs the result. The regression removes all 25 linked
  OCFs and executes the embedded compiler. On Linux, the test applies
  the audited streams and executes LC_MAIN at two independent mappings;
  on Darwin, use codesign and the real dyld loader. Keep RX and RW
  distinct; do not introduce dyld text fixups or change Kernel metadata.

- Run `Check/DarwinArm64/run-native-command-macho` for the direct
  command-line compiler, complete runtime/compiler regeneration from
  LC_MAIN, second-generation direct Mach-O restart, reflective command
  dispatch, nonzero error statuses and original Kernel.Quit/CLOSE.
  Preserve the C argc/argv calling convention across all initialization
  calls; do not mistake C argv for the CP BootInfo string array. The
  Linux mapper must only decode and apply signed Mach-O fixups, not
  substitute code or the original C launcher after the bootstrap.

- Run `Check/DarwinArm64/run-native-gui /path/to/gui-image` with the
  direct command Mach-O rebuilt with CallbackSignature. The test verifies
  processor-13 dynamic foreign imports and actual ARM64 callbacks through
  a freestanding GTK2-shaped ABI fixture on Linux, and uses the actual
  GTK2 dylibs on Apple Silicon. Do not confuse the fixture with GTK
  rendering or the complete BlackBox GUI. Callback procedures currently
  support only module-level void signatures with <=8 64-bit value
  arguments. Do not pass CP-managed heap pointers as foreign userdata
  or let signal callbacks outlive their dynamically loaded module.

- Run `Check/DarwinArm64/run-native-foundation /path/to/foundation-image`
  to compile the original Dates, Fonts, Log, Ports and Services ODC text
  exports and execute the three foundation witnesses. The export adapter
  preserves the original ODCs and changes only three explicit Services
  SYSTEM.TYP address conversions for the LP64 frontend. SYSTEM.THISRECORD
  lowers only explicit 64-bit address/tag pairs for tagged VAR/IN/OUT
  record parameters. The original Kernel trap viewer and TryRec contracts
  remain intact. The platform registers dynamic OCF RX ranges on the
  single CP thread and revokes them when protection is removed or memory
  is unmapped; native signal handlers do not call CP or allocate memory.
  Cross-module traps from registered dynamic code are tested; faults
  from unrelated foreign or revoked code must remain unhandled. Statically
  linked modules outside the original protected entry range are not yet
  registered. Keep this limitation explicit.

- Run `Check/DarwinArm64/run-native-document-foundation /path/to/foundation-image`
  to compile the complete Darwin Math, original Strings and prepared Dialog
  sources with the direct native command compiler. On Linux this test must
  use the dynamically linked AArch64 mapper and real target libm, not
  substitute mathematical fixtures. The Debian dependency installer creates
  cc-dynamic and qemu-dynamic for this purpose; alternatively set
  AARCH64_DYNAMIC_CC and QEMU_AARCH64 for a suitable cross sysroot.
  Preserve Math's binary64 exceptional encodings and original domain trap
  143, plus the numbered Power and Real preconditions. Dialog's source
  export adapts runtime concatenation to a GC-owned exact-length array and
  explicitly bounds untagged string views; keep the original ODC untouched.
  Test real resource files, GC, lists/trees and both Mach-O mappings.
  General aggregate SYSTEM.VAL lowering remains a blocker for Stores.WriteReal;
  do not change the persistent file representation to work around it.

- Run `Check/DarwinArm64/run-native-stores /path/to/document-foundation-image`
  to regenerate DevCPVarm64 using the prior native compiler, compare its
  OSF with the seed, directly relink the command Mach-O and compile Stores,
  Sequencers, Models and NativeStores using the new embedded backend.
  The new SYSTEM.VAL lowering supports same-sized fixed byte arrays and
  numeric/set scalar bit patterns, in aggregate assignment and scalar
  expression contexts. Do not reinterpret managed references or silently
  accept size mismatches on these new paths. Preserve the original ODC
  serialization code. The test checks primitive file bytes, cyclic graphs,
  shared reference identity, domain joining, cloning, model operation
  dispatch and collection, plus rejection of a mismatched REAL-to-byte-array
  cast. General aggregate rvalues and arbitrary pointer reinterpretation are
  not implemented by this change. The next probe is Meta.PutSStringVal:
  copying to an untagged string requires its explicit runtime bound rather
  than a fabricated heap array length.

- Run `Check/DarwinArm64/run-native-meta /path/to/stores-image` to
  regenerate the backend, compare its OSF, relink the direct command
  Mach-O, compile original Meta and the document framework, and execute
  NativeMeta and NativeDocuments at independent mappings. Raw string
  writes in Meta must retain its explicit prevalidated capacity; never
  infer a heap header from an untagged address. The LP64 open-array
  compatibility correction admits only identical integral form and size
  after frontend checking; record/pointer compatibility remains strict.
  Properties and Views must retain full descriptor addresses. Documents
  export/import is exercised with the original store format. Printing is
  compiled, not tested against a real printer. TextModels compiles, but
  its initialization needs an installed Fonts directory; TextRulers has
  frontend diagnostics 192 and 38, and TextViews is not yet compiled.
  Physical Darwin and GTK2 rendering remain unverified.

- Run `Check/DarwinArm64/run-native-text /path/to/documents-image`
  to compile TextModels, TextRulers, TextSetters, TextViews,
  TextControllers and TextMappers from original ODC exports.
  TextRulers has exactly two decorative embedded-view markers outside
  its facade comment; remove only those in the export. TextModels
  explicitly converts the low character byte modulo 256 into signed
  BYTE range before checked narrowing, preserving the existing
  persistent byte encoding and all compiler/runtime checks.
  NativeTestFonts installs deterministic headless font metrics and a
  reflective Dialog.Call hook before loading TextModels; these are
  test fixtures, not production GTK2 font or dialog services.
  The regression edits ASCII, Latin-1 and wide characters, inserts,
  deletes, copies and serializes models; exercises actual TextSetters
  layout, TextViews and TextControllers caret/selection state; opens a
  copy of the repository Text/Mod/Mappers.odc, edits and registers a
  separate NativeEdited.odc, reopens and compares every text character.
  The original ODC is byte-identical after the test. Both Mach-O
  mappings pass under Linux/AArch64. Physical macOS, actual drawing,
  keyboard/mouse event delivery and GTK2/Pango fonts remain unverified.

- Run `Check/DarwinArm64/run-native-pango /path/to/text-image` to
  exercise real native PangoCairo/GLib/GObject/Cairo libraries and the
  original text framework. On a fresh Debian 13 cross workspace first
  run install-debian-deps and install-debian-pango-deps; the latter
  extracts signed arm64 libraries and DejaVu fonts locally and writes
  an isolated fontconfig configuration. Do not substitute ABI fixtures
  for the Pango/Cairo regression. For Darwin use actual arm64 dylibs,
  with BBCP_GLIB_LIBRARY, BBCP_GOBJECT_LIBRARY, BBCP_PANGO_LIBRARY,
  BBCP_PANGOCAIRO_LIBRARY and BBCP_CAIRO_LIBRARY full-path overrides if
  necessary; rebuild kernel-shared from the new foreign.c.
  DarwinHostFonts uses a 72-point-DPI Pango context and converts
  Pango units to the original 12700-units-per-point coordinates.
  It interns fonts to preserve reference identity in Attributes.Equals;
  the strong cache retains distinct fonts until exit (Kernel.Identifier.typ
  is still 32-bit, so do not pretend ThisFinObj is a safe LP64 weak cache).
  Foreign descriptions are released by finalization; contexts/layouts
  and GLib allocations have explicit ownership. Latin-1 short strings,
  valid UTF-16 pairs, and replacement glyphs for isolated surrogates are
  measured without changing the model or serialized text.
  DarwinHostDrawing supplies initial rectangular fill and baseline-aware
  PangoCairo text primitives on a borrowed Cairo context in point units.
  It is not yet a complete Ports.Port/Rider, a screen renderer or a
  GTK widget. The test checks actual ARGB32 pixels and saves a PNG,
  repeats the original editing/layout/ODC tests with real fonts at two
  Linux/AArch64 mappings, and uses a separate reflective Dialog.Call
  test hook. Physical Apple Silicon, actual desktop window/event
  integration, and a production Dialog.Call service remain pending.

- Run `Check/DarwinArm64/run-native-text-render /path/to/pango-image`
  for the first original TextView raster rendering on ARM64. The
  DarwinHostPorts adapter implements a 72-DPI offscreen screen port
  (one port coordinate = one point = 12700 BlackBox units). Cairo
  contexts are borrowed; detach the port before destroying the context.
  Each rider holds its own absolute clip rectangle, applied with Cairo
  save/clip/restore around each operation; Move shifts the clip, not the
  drawing coordinates already converted by Ports.Frame. Use the
  original Views.SetRoot, AdaptRoot and RestoreRoot pipeline. The test
  checks clipped red pixels, independent riders, actual black glyph
  pixels and exports NativeTextRender.png, in addition to the existing
  Pango text and ODC regression at two independent mappings.
  OpenBuffer/CloseBuffer currently bracket direct offscreen drawing,
  not GTK double-buffer presentation. SaveRect reports failure.
  At this stage oval/Bezier drawing, scrolling, input, cursor changes
  remain explicitly unsupported; see the following text interaction stage.
  Space decorations are preliminary. Do not claim the complete GTK2
  desktop/editor or physical macOS execution from this witness.

- The text-render regression now exercises native Pango layout cursor
  positions and hit testing. Use full shaped layouts: UTF-8 byte indices
  and Pango trailing scalar counts must map back to original UTF-16
  code units, with valid surrogate pairs kept together and malformed
  units matching the replacement-glyph policy. Strong caret positions
  are used; the original TextViews layout is not a complete bidi editor.
  NativeTextRender tests ligature-bearing Latin text, SHORTCHAR, empty
  strings, combining marks, valid surrogate pairs and isolated surrogates.
  It checks original TextViews.GetThisLocation/ThisPos and original
  TextControllers.MarkCaret/MarkSelection, verifying exact restoration
  of opaque screen pixels after paired show/hide calls and exporting
  NativeTextSelection.png. A synthetic Controllers.EditMsg goes through
  the original controller and verifies the inserted model character.
  MarkRect uses reversible white Cairo DIFFERENCE on an opaque 72-DPI
  raster, clipped before drawing; dim modes use 25/50/75% stippling.
  Hilite is monochrome inversion, not a GTK theme color. Show/hide are
  paired toggles, as in the original XOR model; this is not an overlay
  compositor for translucent surfaces. Actual GTK input, scrolling,
  SaveRect/RestoreRect and window presentation are still pending.

- Apple Silicon tests through native text interaction were reported passing
  on 2026-12-05. The upstream Darwin SIGTRAP handler recognizes the ARM64
  breakpoint exception class (ESR.EC = 0x3c). Keep that distinction from
  asynchronously delivered signals and retain the alternate-stack fix.
- The raster stage extends DarwinHostPorts with Cairo ellipses and cubic
  Bezier paths (closed paths wrap the last endpoint to point zero), and
  device-pixel SaveRect/RestoreRect and Scroll. Capture an independent
  ARGB32 raster before overlapping copies, use SOURCE to preserve pixel
  values, and clip all destination writes to the rider. The attached
  surface must use identity pixel coordinates. Saved buffers belong to the
  port, may not nest, survive keepBuffer, and are destroyed on dispose or
  Detach. Newly exposed scroll pixels are undefined. The regression checks
  exact pixels in all four diagonal scroll directions, repeated restores,
  outside-clip preservation and filled/outlined geometry. Real GTK input,
  cursor changes and window presentation remain pending.

- The raster stage was reported passing on physical Apple Silicon. The
  following GTK2 document stage uses DarwinGtkDocument, an original
  TextModels/Views/Documents model and a GTK2 drawing area. The Cairo image
  backing store uses 72-DPI pixel coordinates and is replaced on resize;
  HostPorts.Rebind preserves the original root and rider references.
  A narrowly typed C expose-event adapter translates GTK's gboolean
  result to the existing CP void/pointer callback convention. No managed
  CP reference crosses the GObject boundary. Destroy the widget before
  releasing the document or unloading its callback module.
- Run Check/DarwinArm64/run-native-gtk-document /path/to/text-interaction-image
  on Apple Silicon with GTK2/Quartz available and an interactive desktop.
  It compiles with the existing image, checks expose, native text pixels,
  window resize and destroy, and closes automatically. Add --interactive
  to keep the original TextView displayed until the window is closed.
  BBCP_GTK2_LIBRARY and BBCP_GDK2_LIBRARY override Quartz/X11 sonames.
  On Linux use a real GTK2 target library and an accessible X server.
  Explicit --fixture uses a GTK/GDK ABI witness with a real Cairo image
  target, verifies actual presented pixels and boolean callback return,
  and runs under QEMU at two independent slides. It is not a real window
  or proof of Quartz rendering. The restricted workspace loaded actual
  GTK2 but could not connect to a display server.
- DarwinHostCall is the initial reflective Dialog.Call hook for exported
  parameterless CP commands, including TextControllers.Install during
  TextViews initialization. It returns failure for invalid targets and
  does not implement StdInterpreter parameter syntax or GUI error dialogs.
  Native text-controller installation is asserted by the GTK document
  witness. The window adapter remains read-only: event routing, caret
  updates, keyboard/Unicode, mouse tracking, menus, cursor management,
  document focus/activation and multiple windows are future work.

- For GTK library loading on macOS, a configured BBCP_GTK2_LIBRARY with
  basename libgtk-* now supplies the sibling libgdk-* path automatically
  unless BBCP_GDK2_LIBRARY explicitly overrides it. Keep matching backends;
  never silently ignore an explicit override. The foreign resolver
  reports dlopen/dlsym failures with the requested alias and path.
  NativeGtkLoad reports Kernel.GetLoaderResult without rebuilding the
  seed compiler. The GTK fixture tests sibling resolution and a deliberate
  missing-GDK override (loader result 1 with importing/imported names).
  The earlier native Pango archive also passes this regression.

- The DarwinGtkDocument keyboard stage is a native compiler/controller
  regression witness, not a second production GTK2 backend. Its key events
  are routed through original Views.ForwardCtrlMsg/Controllers.EditMsg.
  DarwinHostSequencer extracts the operation/script/undo/redo algorithms
  from System/Mod/Windows.odc, replacing window-list delivery with one
  root; that root receives model and view broadcasts synchronously.
  Without an attached sequencer, edits mutate the text but fail to update
  the caret and layout state. The fixture tests the GTK key callback
  boolean result, input and selection, undo/redo and raster redraw at two
  independent mappings. It does not prove physical keyboard delivery.
  Direct BMP input is supported; IME/dead keys, supplementary scalar-safe
  editing, mouse tracking and full focus/clipboard integration are not.
- Production GUI direction, agreed with the user: reuse the existing
  Linux AMD64 GTK2 backend, not a second Darwin implementation.
  Lin/Mod64/Gtk2{GObject,Gdk,Gtk}.odc and Lin/Mod/Gtk2{GLib,Pango}.odc
  are the source base. A native compiler probe successfully emitted all
  five interface symbol files after moving GdkEventFunc below GdkEvent
  and removing Gdk's decorative U+FFFC export markers. Preserve the ODCs.
  Next, adapt library identities to GTK2 Quartz, verify LP64 structs,
  implement required typed foreign procedures/callbacks and ccall16/varargs
  semantics, and compile the original LinPorts/LinFonts/LinBackends with
  Windows/StdWindows dependencies. Avoid Linux-only OS services on Darwin.
  The DarwinGtkDocument witness is retained solely for regression testing.
- Run `Check/DarwinArm64/run-native-lin-gtk /path/to/text-interaction-image`
  for the shared Linux GTK2 interface path. The exporter reads seven
  original Lin ODC interfaces (using Mod64 for GObject/Gdk/Gtk), maps their
  ELF library names to the existing portable resolver aliases, relocates
  one Gdk forward declaration and removes decorative embedded-view markers.
  It normalizes only eleven explicitly audited fixed-prototype ccall16
  declarations to ccall; this is not general ccall16 or variadic support.
  The native regression uses the real target libraries, checks selected
  GdkEventKey, GdkColor and GtkSelectionData LP64 offsets, key conversion,
  pointer-sized GType, Pango description allocation/size/free and Cairo
  integer/pointer/REAL calls. It requires no display server. Linux/QEMU
  passed at independent Mach-O mappings; physical Quartz and the remaining
  structures have not been verified. Preserve the original ODCs.
  Next use the original Windows/StdWindows, StdRegistry and StdCFrames
  dependencies to compile LinFonts and LinPorts. General foreign untagged
  array/record arguments, typed callbacks and true Apple ARM64 variadic
  parameter layout remain open; do not disguise them as fixed prototypes.
- Run `Check/DarwinArm64/run-native-windows /path/to/text-interaction-image`
  to regenerate DevCPS and directly relink the same native compiler image,
  checking that the scanner OSF is unchanged. The wide scanner's auxiliary
  SHORTCHAR shadow explicitly retains low bytes; the full CHAR array is
  still authoritative for wide literals. Do not remove runtime narrowing
  checks. The initial frontend preparation and incremental test use the
  same scanner adapter. The test covers wide literals including one that
  exceeds the scanner's 256-character temporary buffer.
- The original shared Windows, StdScrollbars, StdDocuments, StdRegistry,
  StdCFrames and StdWindows all compile to native processor-13 OCFs.
  The export removes four decorative markers from StdDocuments and ten
  from StdWindows plus its trailing documentation. Four title string
  concatenations use exact-length GC-owned temporary arrays and normal
  checked assignment; original ODC files are untouched. NativeWindows
  exercises the original StdWindows.Init and its Unicode title defaults,
  standalone sequencer dirty state, operation/script undo/redo, GC and
  StdDocuments installation, original document/domain construction and
  uninstallation at two Linux/AArch64 mappings. No GUI backend is mocked
  or installed for this witness; window presentation and selection events
  are untested. The LinFonts export probe gets through the frontend after
  removing its leading decorative marker, but fails in Init at an
  unsupported foreign call (Pango ccall16 remains a likely cause). Next
  implement the safe foreign ABI subset needed by LinFonts rather than
  replacing the font module. Physical macOS testing remains pending.

- The shared GTK2 font ABI stage adds a deliberately narrow foreign
  parameter rule in DevCPVarm64: an IN untagged one-dimensional CHAR or
  SHORTCHAR array is a single C address, not a CP open-array pair. Character
  widths must agree; no writable raw arrays or aggregate value parameters
  are enabled. The ordinary tagged CP open-array ABI is unchanged.
  The audited fixed-prototype Pango/PangoCairo export list now includes
  font family, style, weight, absolute size, context/metrics and layout
  operations; true variadic declarations remain untouched.
  Run `Check/DarwinArm64/run-native-lin-gtk /path/to/text-interaction-image --rebuild`
  to rebuild and relink the native headless backend (checking its OSF),
  then exercise literal and variable family strings, real Pango metrics,
  layout measurement and Cairo rendering without a display.
  The rebuilt compiler and witness passed Linux/AArch64 at two mappings.
  The original LinFonts probe advances from Init to SStringWidth
  (unsupported parameter). General nullable OUT records, pointer
  conversions, GLib conversion arguments and concatenation still need
  work before the full original font module can run. Physical Quartz
  remains untested.

- Shared LinFonts now compiles completely. CPVarm64 lowers nullable
  foreign reference parameters as one address (only scalar or untagged
  record references; NIL requires [nil]), C character-array decay to
  matching untagged pointer types, and dollar views wrapped by a character
  widening conversion. The shared GLib exports correct the two conversion
  prototypes to LP64 C long/size_t output counters. Tests exercise full
  eight-byte outputs, UTF-16 to UTF-8, Pango rectangle outputs in both
  nullable positions, attribute ownership, and short-to-wide raw strings.
  No aggregate-by-value or general variadic ABI support is implied.
- Kernel.Identifier.typ was still INTEGER in the original LP64 source.
  It now uses SYSTEM.ADDRESS in the prepared native Kernel source. The
  old layout already had eight bytes before obj, so descriptor/heap and
  Identifier record size/obj offset are unchanged; its public symbol
  fingerprint changes and consumers of Identifier must be recompiled.
  LinFonts uses the existing explicit SYSTEM.VAL(ADDRESS,TYP(Font))
  workaround for the old LP64 frontend's static TYP expression.
  Recompile and relink the Kernel before compiling LinFonts. The original
  finalizer list/cache is used; no strong-cache replacement or address
  truncation is permitted.
- export-lin-fonts.py preserves the Linux ODC and substitutes checked
  character-by-character narrowing and concatenation for two unsupported
  string expressions. Run run-native-lin-gtk IMAGE --rebuild --fonts on
  macOS with the previous native Windows/Registry/CFrames OCFs installed.
  The real-GTK run explicitly initializes GTK before loading LinFonts.
  On displayless systems, --headless-fonts runs in a temporary image copy
  and changes only context acquisition to real PangoCairo. It cannot
  overwrite the production LinFonts OCF. The headless test verified the
  complete original font directory, identity cache, ASCII/Unicode
  width calculation, Pango string round-trip and collection at two
  independent Linux/AArch64 mappings. Xvfb could not open a listening
  socket in the restricted workspace; real GDK/Quartz context initialization
  remains to be verified on physical macOS.
- The LinPorts export probe now reaches backend lowering in MarkRect and
  fails on an unsupported parameter. In particular inspect
  gdk_gc_set_clip_rectangle's typed pointer argument passed as SYSTEM.ADR
  of an untagged record; don't remove checks or substitute the Darwin
  raster witness as a production backend.

- The LinPorts stage adds pointer-sized lowering for SYSTEM.ADR of a
  matching untagged record passed to its typed pointer formal, and address-
  only IN raw arrays of identical scalar or untagged record element type.
  No hidden length, aggregate value, or implicit unsafe pointer cast is
  introduced. The borrowed data must remain valid for the foreign call.
  Pure GDK region tests verify real rectangle read/write arguments and
  polygon arrays, including a borrowed tagged CP open array (fixed and
  heap actuals) with explicitly checked x/y offsets and element size.
- The original LinPorts now compiles completely; export-lin-ports.py
  rewrites three aggregate SYSTEM.VAL point-array casts into explicit
  address borrows and one record copy into field copies. The original
  GDK operations, clipping, drawing, recursive Bezier, XOR, bitmap save/
  restore and scrolling algorithms remain. The Cairo and Pango fixed
  prototype allowlists were extended only for the calls this module uses.
  NativeLinGtk checks selected LP64 GtkWidget, GtkStyle and GdkGCValues
  offsets used by LinPorts in addition to previous ABI regressions.
- Run run-native-lin-gtk IMAGE --rebuild --ports on physical macOS.
  The test initializes GTK before loading LinFonts or LinPorts and uses
  the original drawing-area window with GDK pixel readback. It tests
  port/rider construction, line/rect/oval/polygon/Bezier, clipping, text,
  XOR round trip, repeatable save/restore, and scroll overlap. Newly
  exposed scroll pixels are intentionally not asserted. Linux/QEMU
  compiled the complete production module and the real-display witness;
  physical drawing and readback remain unverified because the restricted
  workspace cannot start an X display.
- The --headless-ports mode compiles the production modules then runs
  only a temporary copy, using the existing real PangoCairo font fixture
  and omitting LinPorts widget/cursor initialization. It tests actual
  port/rider state, tagged/untagged point layout, ASCII and Unicode Pango
  position/index round trips, and GC at two independent ARM64 mappings.
  It does not test the window drawing operations. Next port LinBackends
  with its original LinFileDrops, Gtk2Util, Gtk2Keysyms, StdDialog and
  StdMenuTool dependencies and typed GTK signal callbacks.

- Physical macOS LinPorts test reached the first black-versus-white
  assertion (BRK #0); buffered white, unbuffered black and buffered black
  all returned zero using GdkImage. The user reports an LG UltraFine
  scaled display. Do not assume a production drawing bug yet. The next
  witness uses GdkPixbuf RGB byte readback, flushes GDK, compares offscreen
  pixmap color allocation and explicit RGB foreground with window drawing
  and keeps the pixel assertions. The direct GTK2 C reference in
  Check/DarwinArm64/gtk-readback-reference.c prints allocation/drawable
  sizes and both pixel APIs, independent of the CP ABI. The headless
  test verifies actual GdkPixbuf byte values and foreign lookup, but
  native Quartz readback remains unverified.

- Apple Silicon user confirmed offscreen pixmap white=16777215 and black=0
  for both APIs; direct window reads remained zero in both CP and native
  C with equal 160x120 allocation/drawable sizes and depth 24. The normal
  GTK expose-event reference visibly presents both direct and pixmap black
  squares. This is not evidence that the compiler is broken. Keep window
  presentation separate from pixel assertions.
- LinPorts now has an optional caller-owned same-depth GdkDrawable
  target, selected only while testing the original drawing methods.
  With NIL target the original GtkDrawingArea path, paint begin/end,
  save/restore GC, invalidation and cursor/input behavior remain. The
  pixmap path uses the same drawing/Bezier/XOR/save/restore/scroll
  implementation, skips window-only paint and invalidation, and uses
  its own saved GC for restoring. Detach before releasing the pixmap;
  do not switch targets while a saved rectangle exists. The GDK Cairo
  declaration now takes GdkDrawable, matching the C API. Consumers must
  be rebuilt for the changed LinPorts type. The combined headless suite
  and real-display regression compilation passed; actual pixmap Rider
  pixel tests await Apple Silicon verification.

- Physical Apple Silicon user reported the offscreen LinPorts pixmap
  regression passed. Use the original LinPorts window path for actual
  retained window presentation; do not infer Quartz window readback from
  offscreen tests.
- Shared LinBackends now compiles completely along with Console,
  StdDialog, StdApi, StdCmds, StdLinks, StdMenuTool and LinFileDrops.
  export-lin-backends.py retains the original ODCs and uses exact-length
  GC-owned string concatenation adapters, explicit fixed Language copy,
  pointer-sized signal IDs, and a checked discriminator before casting
  the raw Gdk configure event. Correct ButtonPressSignal's result to
  INTEGER (gboolean), and compare EncodeShortcut addresses at full width.
  File-drop callbacks compile; actual drag/drop and Console installation
  are not verified.
- DevCPVarm64 accepts module-level ccall callbacks with up to 8 integer
  register parameters: INTEGER/LONGINT/raw pointers by value and untagged
  record references, returning void, INTEGER/LONGINT or raw pointer.
  No nested callback, managed pointer, hidden tag/length, floating or
  stack argument ABI is enabled. Gtk2Gdk event pointer flags must be
  explicitly untagged for the inline/forward pointer types. Tests check
  event layouts used by original callbacks. The GTK2 signal connect
  result and LinGtk2Util wrappers now retain gulong IDs; unblock action
  is 2, block 1, disconnect 0 (GTK2 compatibility macros).
- Run run-native-lin-gtk IMAGE --rebuild --signals for real GtkAdjustment
  callback connect/after/block/unblock/disconnect, full-width user data,
  signed callback return and raw record references through GLib sort,
  local managed root retention during Kernel.Collect inside a callback,
  and URI conversion. A clean rebuilt image passed the complete
  --headless-backends suite at two mappings, including the previous
  font/port regressions. Both backend and physical display witnesses
  have been compiled. Run --rebuild --backends on Apple Silicon for
  actual typed expose callback and original StdWindows document opening,
  restoration and close. GTK must be initialized before loading
  LinFonts/LinPorts/LinBackends; StdWindows.Init and StdDocuments.Install
  precede the backend initialization. Do not claim actual window
  execution from these compile-only witnesses.

- Physical macOS successfully passed LinPorts pixmap and typed GTK expose
  callback tests. The first LinBackends startup trapped 203 in
  TextModels.Attributes.InitFromProp because StdDialog imports TextModels
  before LinFonts has installed Fonts.dir. Reproduced that exact nil
  dereference on QEMU by loading StdDialog alone; then reproduced trap
  100 in Dialog.Call from TextViews.Init when the CallHook was absent.
  NativeLinBackendsStart explicitly initializes DarwinHostCall and
  LinFonts before StdWindows.Init/StdDocuments.Install and before
  loading NativeLinBackends. Do not change TextModels or weaken checks.
- NativeLinBackendDeps now exercises the same dynamic load ordering,
  checks the original backend directory was installed and verifies all
  dependencies already loaded, rather than preloading them individually.
  It runs in the headless-backends temporary image with the existing
  headless font/port fixtures, passes at two independent ARM64 mappings
  and collects afterward. No display exists; GDK screen dimension
  warnings are expected and actual GUI window construction is still
  a physical-display test. Compile-only success must not be advertised
  as initialization/runtime success.

- Physical Apple Silicon user confirmed the backend initialization patch
  passed. The original System/Mod/Loop.odc is now exported unchanged
  (apart from embedded ODC decoration). The --loop option to
  run-native-lin-gtk compiles it and executes NativeLinLoop with the real
  GLib default context, a repeating timeout and a module-level ARM64
  ccall callback, immediate and scheduled Services.Action work, window
  validation substitute, exit guard and source removal. Passed under
  AArch64/QEMU at two mappings, using a rebuilt compiler. The fixed
  g_timeout_add signature uses SYSTEM.ADDRESS for the callback, as with
  g_qsort_with_data; pass SYSTEM.ADR of a matching module-level ccall
  procedure. This is a displayless event-loop witness, not the complete
  LinInit startup sequence or a physical GTK event loop validation.

- Physical Apple Silicon user confirmed the shared Loop regression passed
  with --rebuild --loop. Always supply the full CLI including --rebuild
  for the original foundation image; do not assume the user's image
  contains a regenerated compiler or prebuilt framework modules.
- The original Lin/Mod/Mechanisms.odc is exported unchanged except ODC
  decoration. Run run-native-lin-gtk IMAGE --rebuild --headless-mechanisms
  under QEMU or --rebuild --mechanisms on an Apple Silicon GTK2 display.
  It compiles original LinMechanisms and tests the installed hook through
  the original Mechanisms wrappers and a real document/controller plus
  LinPorts rider. The test supplies a synthetic document root context;
  it does not bypass Views.SetRoot preconditions. It covers four focus
  resize cursor directions, inside/outside, selection corner/NIL-view
  behavior, fixed resize preference, controller noCaret and GC.
  The headless mechanism test passed at two independent AArch64 mappings.
  Live border drawing, resize tracking, drag/drop and pick are compile-only;
  PopUpAndSelect is an existing unimplemented Linux GTK2 TODO, not a new
  ARM64 regression. Do not advertise the entire GUI mechanism as verified.

- Always verify each ARM64 patch under QEMU before delivery, as explicitly
  requested by the user. Rebuild the compiler where necessary and give the
  complete CLI on the original foundation archive. Do not substitute
  compile-only coverage for runtime evidence.
- Keep Check/bbcp-apple-silicon-tests.md updated with pending physical
  tests so the user can batch them when Apple Silicon is available. Do
  not ask the user to test each intermediate patch in isolation.
- LinClipboard is now exported from the unchanged original ODC, with
  interned clipboard/string atoms rather than X11 constants, C gboolean
  selection conversion and clear callback, stable guint target info
  IDs, full-width callback data and signal IDs, explicit bounded copy of
  foreign selection text, and exactly sized managed string adapters.
  GtkSelectionData needs explicit padding before both pointers after
  INTEGER fields: data offset 32, length 40, display 48, size 56.
  NativeLinClipboard installs the original hook and exercises real
  gtk_selection_data_set and g_free, Unicode BMP and LF/CR conversion,
  escaped Unicode and empty strings. The same Remember/ConvertCopyData/
  ClearSnapshot operations used by the real GTK callbacks are exercised
  after source deletion and collection. Thin ccall entry points compile;
  actual clipboard ownership and selection dispatch through the Quartz
  window system remain physical checks. The original Utf module handles
  BMP text, not full Unicode scalar/surrogate-pair conversion. Do not
  claim interprocess clipboard paste or supplementary Unicode support.

- Keep the cumulative Apple Silicon runbook at Check/bbcp-apple-silicon-tests.md
  (user's chosen location), updating it in each patch. LinEnv is the first
  LinDialog dependency port: reuse the original option parser and Utf
  result codes, read the raw native BootInfo argv vector and resolve
  getenv through libc (libSystem on Darwin, libc.so.6 on Linux).
  The direct Mach-O writer now emits startup stores for argv@8, argc@16
  before module initializers, preserving the original BootInfo layout.
  The --rebuild path must compile CPMachO.cp and relink twice because the
  first linker invocation still uses the statically loaded previous
  writer. NativeLinEnv tests synthetic -key value and --key=value
  argument vectors, flag/empty values, env fallback and precedence,
  missing/truncated values, UTF-8 and the actual native BootInfo fields,
  then installs a test Dialog.GetParHook using the same LinEnv delegation
  as original LinDialog. Both real AArch64 mappings passed. The headless
  compiler dispatcher still accepts only Module [Command] or compile;
  the synthetic vector verifies the eventual GUI startup option parser.
  LinDialog's remaining modal widgets, platform file locator, status
  menu, external-process and beep hooks have not yet been ported.

- LinDialogPaths is extracted from original Lin/Mod/Dialog.odc, preserving
  SplitFileName and FindConverter as reusable file chooser helpers. It fixes
  root directory preservation, rejects truncated directory or basename
  rather than returning half a path, and avoids truncated converter suffix
  matching. The original ODC is unchanged. Run run-native-lin-gtk IMAGE
  --rebuild --dialog-paths with the document foundation OCFs present.
  NativeLinDialogPaths passed after native compiler rebuild under QEMU at
  two independent mappings, including actual Converters.Register and lookup
  after collection. This is the path handling stage, not a port of the
  complete LinDialog module: real chooser widgets, native locator hooks,
  external process dispatch, status/menu and beep still need integration.

- LinDialogLoc reuses the original HostLocHook implementations from
  Lin/Mod/Dialog.odc with DarwinBootFiles.IsHostLoc/GetLocatorPath.
  Keep Location private and preserve the existing record representation.
  Invalid or other directory locators are rejected; checking a locator
  tests its ownership and validity, not whether a directory exists.
  The hook resolves relative paths against the actual process cwd through
  libc getcwd, preserving absolute paths, and refuses truncated output.
  DarwinBootFiles still has its original Files.Name-sized path limit;
  no long-path or Unicode supplementary-scalar support is claimed.
  Run run-native-lin-gtk IMAGE --rebuild --dialog-loc --dialog-paths.
  The rebuild compiles DarwinBootFiles before statically relinking, so the
  new exported procedures are present in the running image. QEMU passed
  at two independent ARM64 mappings: root/current/standard/custom paths,
  relative nested locators, absolute and accented paths, short buffers,
  invalid/foreign/NIL locators, GC and real Files.Old/Length/Close using
  the returned absolute path. Original GTK2 and LinDialogPaths witnesses
  also passed. A physical chooser and the other LinDialog hooks remain
  unimplemented; do not claim complete dialog startup.

- LinDialogChooser now ports the original LinDialog open/save/folder flow,
  retaining RunDialog and converter wrappers from the ODC, adapting the
  construction, filename conversion/ownership and locator path handling.
  Do not use the original fixed-looking 8-argument variadic GTK declaration
  on Darwin ARM64: gtk_file_chooser_dialog_new is called with the four
  named parameters and NIL first button, then gtk_dialog_add_button adds
  buttons through a fixed ABI. The setter returns C gboolean and the
  GLib g_filename_from_utf8 signature uses LP64 lengths/counters.
  Gtk filename strings are separately owned by GLib and copied before
  invoking tagged Utf; both allocations are freed. Cancellation and
  rejected selections clear loc/name and never write a file.
- Run run-native-lin-gtk IMAGE --rebuild --env --chooser --loop.
  --chooser implies --dialog-loc and --dialog-paths. The new fixture
  initializes actual GTK2, constructs modal open, save, accented save,
  folder and cancel dialogs and responds with a GLib timer. It opens
  Kernel.cp through the returned locator and verifies the file length;
  save only checks the proposed filename. No displayless substitute
  is used. Under Linux install host xvfb (user-local package extraction
  also works) and run under Xvfb, e.g. xvfb-run -a with an ordinary Linux
  environment. In this workspace Unix sockets were blocked, so Xvfb
  ran with -listen tcp -nolisten local -nolisten unix and DISPLAY set
  to 127.0.0.1:100; xdpyinfo verified the connection before tests.
  The complete rebuild, native environment, locator, pathname, chooser
  and Loop tests passed at two independently mapped QEMU ARM64 addresses.
  Quartz execution remains pending; no physical Apple Silicon result is
  inferred. Original Views/StdCmds GetSpecHook and Dialog.GetHook
  installation, the SafeAction construction trap recovery, and the
  remaining modal widgets are still pending for integrated LinDialog.

- LinDialogHooks extracts the original Views.GetSpecHook methods and installs
  the same hook in Views and StdCmds. StdCmds.OpenDialog on non-Windows
  dispatches Dialog.StdGetHook rather than GetSpecHook, so the adapter also
  installs a StdGetHook: run the native modal chooser, set cancel and the
  native locator/name, and defer the GetAction.Do callback through the
  original Services queue. Never execute the completion while the dialog
  is still open. The supplied title is mapped; the default converter
  name is preserved. Type filtering and an interactive converter selector
  are not yet implemented.
- Restore the original Services.SafeAction boundary for chooser
  construction. CreateProtected returns NIL on a caught trap; GetFileSpec
  consequently cancels. NativeLinDialogHooks deliberately triggers a CP
  assertion inside that boundary, verifies the trap viewer and recovery,
  then opens more real dialogs. The original fatal message UI is still
  pending. Do not infer recovery from arbitrary GTK native faults from
  this synthetic assertion witness.
- Run run-native-lin-gtk IMAGE --rebuild --env --dialog-hooks --loop on a
  graphical GTK2 display. --dialog-hooks implies chooser, locator, path
  and fonts. Load DarwinHostCall and LinFonts before StdCmds/TextModels.
  The fixture calls the original Views.Old/Register (with a test ViewHook
  that reads Kernel.cp and validates register arguments without writing),
  checks converter lookup and cancellation, then validates accepted and
  canceled deferred GetAction callbacks after collection and actual
  StdCmds.OpenDialog cancellation through the non-Windows path. It does
  not yet verify opening/saving a complete document via StdCmds.
  The Debian 13 user-local environment can be restored using
  install-debian-deps, install-debian-pango-deps, and the new
  install-debian-gtk-deps. The last script installs the target GTK2
  dependencies and host Xvfb; its package list is verified on Debian 13
  only. A real display is required; in the sandbox use TCP Xvfb as above.
  The complete rebuild and LinEnv, chooser, Loop, and framework-hook
  regressions passed under ARM64 QEMU with real GTK2/Xvfb at two
  independent mappings (font directory witness also passed).

- LinDialogMessages extracts original ShowHook, GetOK, DirtyHook, GetColor
  and GetFont methods and installs a complete Dialog.GetHook (including
  the chooser-backed GetIntSpec/GetExtSpec). Use a NIL named format for
  gtk_message_dialog_new, then g_markup_escape_text and the fixed
  gtk_message_dialog_set_markup to preserve literal messages without
  crossing the Darwin variadic ABI. Free GLib strings. Explicitly add
  Cancel to yes/no/cancel and dirty-document questions; delete events
  cancel when that response is offered. Use the public color selection
  accessor and a raw gdouble buffer address, not a CP fixed-array VAR
  foreign parameter. Copy/free the returned font-name allocation before
  passing it to original LinFonts; free its temporary Pango description.
- Run run-native-lin-gtk IMAGE --rebuild --env --messages --loop --clipboard.
  --messages implies real GTK2 display, chooser/hooks, fonts, ports,
  signals and backends. This complete run passed under ARM64 QEMU/Xvfb,
  including actual message label inspection, response buttons, guarded
  dirty-window cancel/discard, RGB roundtrip, font accept/cancel and
  existing clipboard/backend tests. New modal tests ran at two independent
  mappings. The GTK warning about windows larger than 32767 pixels was
  observed during backend/dirty-window tests despite passing assertions;
  window geometry still needs investigation. No actual document save is
  tested. The original ShowParamStatus maps text and forwards it to an
  installed status sink, otherwise logs it; wire StdMenus.SetStatus at
  menu integration. Full font options and non-ASCII family handling
  retain existing LinFonts limitations. Fatal chooser construction
  message integration, external processes, beep and menu/status UI
  remain pending. Quartz execution remains unverified for this patch.

- LinDialogProcess preserves the original shell command and deferred action
  interface, but uses GLib g_spawn_async and g_child_watch_add rather than
  executing CP heap allocation, logging and UTF conversion in a forked GTK
  child. Keep argv a raw NULL-terminated vector of 64-bit C pointers;
  GPid/status are 32-bit C integers. Convert UTF-16 and CR to UTF-8 and LF
  before spawning; leave filename arguments literal. The traced child list
  retains callback actions until GLib reaps the child; queue completion
  via Services.DoLater on the GUI thread, even for a nonzero child exit.
  Use /usr/bin/open -- on Darwin and xdg-open on Linux; prefix a leading
  hyphen in a relative filename with ./ to prevent option interpretation.
  The module also installs the original GDK beep hook.
- LinDialog composes the shared chooser, locator, framework, message,
  parameter, process and beep installers. Deliberately use the existing
  Dialog.linux (Unix/non-Windows) framework branch, not a new platform ABI.
  Load after GTK initialization, native HostCall and font directory setup.
  --messages now includes --env and --processes; the headless process
  regression can also run independently with --processes. The runbook
  in Check/bbcp-apple-silicon-tests.md includes the new checks. The
  status sink is connected to StdMenus.SetStatus by LinDialog.Init.
  Original StdMenus compiles with only dynamic string concatenation
  rewritten via tagged Join3, preserving the original ODC. --menus
  implies --messages and verifies actual directory/shortcut/command and
  status routing after GTK/font and original document/window setup.
  Actual menu display/interaction, resource-driven configuration and
  full application startup remain pending, as does physical macOS
  opening via /usr/bin/open.
  Verified with the rebuilt native compiler and linked image under ARM64
  QEMU and real GTK2/Xvfb: process callbacks and UTF-8/CR output at two
  mappings, Linux literal opener argument and reaping, integrated dialogs,
  menu directory/main line/shortcut/command/status at two mappings, and
  previous environment, locators, chooser, Loop, fonts, ports, signals,
  backends and clipboard regressions. The existing >32767-pixel GTK
  warning persists; physical Quartz results are still pending.

- StdLog, StdGrids, StdTiles and StdConfig now export from their original
  Std/Mod ODCs. Only fixed-array parameter adaptation is needed in
  StdTiles.OpenAs/SaveAs and StdConfig.SetupWorkspace: use local
  Views.Title and Files.Name values instead of passing dynamic string
  views to fixed-array value parameters. Keep original signatures,
  original files and resource bytes unchanged. Do not claim workspace
  serialization or save/open commands are verified by this change.
- --workspace implies --menus/--messages and performs two regressions
  after the normal GTK2 suite. It copies the image into a temporary
  directory and installs original repository */Rsrc/Menus.odc files
  exclusively there. NativeMenuResources uses real StdDialog ViewHook,
  StdDocuments document converter, TextViews and StdMenuTool.UpdateAllMenus
  with explicit and wildcard subsystem includes: match Ctrl+N, Ctrl+D
  (Dev) and F2 (Std) by command name and encoded key.
- NativeStdConfig calls the original StdConfig.Setup without first
  duplicating StdWindows.Init / StdDocuments.Install in the test starter.
  Verify a two-tile StdGrids root, visible LinBackends GTK window, correct
  title, log window, scheduled Services stepping / StdWindows.Validate,
  and post-GC GTK visibility. The genuine setup calls
  StdFilesBrowser.SetupPlaces and StdColorDialog.Init; these are not
  available yet and the existing DarwinHostCall reports failures. Do
  not replace those modules with stubs or suppress the diagnostics.
  StdInterpreter compilation currently fails in CallProc on the
  FixParams pointer-element open array (distinct anonymous POINTER TO
  Meta.Value type descriptors); do not weaken compiler type checks.
  Full LinInit, platform registry/language/dates, actual menu interaction,
  parameterized commands, resource-driven tools, printers and raster
  registration remain outstanding.
  The full --rebuild --workspace --loop --clipboard regression passed
  under ARM64 QEMU/Xvfb. Both new resource and workspace witnesses
  completed at two independent mappings. Existing >32767-pixel GDK
  warning remains in the earlier backend tests. Native Quartz is pending.

- The StdInterpreter blocker in the previous stage is resolved. ARM64
  open-array lowering now accepts equivalent pointer element types using
  DevCPT.EqualType, with the same pointer form, sysflag and untagged state
  and scalar layout. This mirrors CPB.DynArrParCheck for equivalent
  anonymous pointers instead of requiring identical Struct objects.
  Do not remove the existing scalar, tag, rank or incompatible-type
  checks. NativePointerArrays verifies IN, VAR and value-copy semantics,
  lengths, mutation isolation and GC; NativePointerArraysBad must fail
  with frontend diagnostic 66 for different record base types.
- StdInterpreter exports unchanged from Std/Mod/Interpreter.odc except
  materialization of the original composed diagnostic string. The
  native command witness uses original Meta.ParamCallVal and Kernel.Call
  for integer widths, REAL/SHORTREAL, BOOLEAN and open CHAR arguments,
  command sequences, rejected arguments, missing procedures and error
  reporting. NativeInterpreterMenus exercises original StdDialog
  parameterized guard and StdMenus.Execute with integer/string command
  arguments and the original CallHook.
- --interpreter runs the compiler and interpreter witnesses; --workspace
  implies it. The workspace starter now loads StdInterpreter before
  LinFonts (DarwinHostCall remains available for earlier bootstrap-only
  witnesses). Original StdColorDialog compiles unchanged and
  StdConfig.Setup installs its asynchronous GetColorHook. Verify the
  color tool window opens; interactive selection is pending. The
  separate synchronous GTK2 color hook remains unchanged.
  StdFilesBrowser.SetupPlaces is still absent; original StdConfig
  supplies an empty error message to the interpreter for this optional
  command. LinRegistry, LinLang, LinDates, LinGui, LinConfig and actual
  LinInit startup remain outstanding.
  Rebuilt and relinked the native compiler twice (stable backend OSF),
  then ran --workspace --interpreter --loop --clipboard under ARM64
  QEMU/Xvfb. Both independent mappings completed the pointer-array,
  interpreter, parameterized menu and workspace/color witnesses; the
  incompatible-array rejection and previous GUI regressions passed.
  The existing large-window GDK warning persists; Quartz not yet tested.

- LinRegistry, LinLang and LinDates now export from original Lin/Mod ODCs.
  LinRegistry retains the version-1 Stores.Reader/Writer file format,
  original typed read/write hooks, startup-command lookup and metric-system
  initialization. Use LinEnv.GetParFrom(0,0,"HOME",...) for actual process
  environment (not CLI override), decode UTF-8 module names before
  Meta.Lookup, construct the registry locator with tagged arrays and
  reject overlong path/key/value or caller read buffers rather than
  truncating. Registry format compatibility is preserved; malformed
  pre-existing registry data is not covered by this witness.
- LinLang uses the original LANG parsing and persistent language hooks,
  with bounded UTF-8 environment decoding; default C locale maps to
  empty language and ASCII as before. LinDates uses original date
  conversions and platform strftime, with LP64 time_t/size_t and C
  struct tm layout. DarwinDateNative explicitly pads after nine C ints
  (the untagged CP record otherwise measured 52 bytes); tm_gmtoff is
  signed 64-bit at 40 and tm_zone is a pointer at 48. Verify 56 bytes,
  local/UTC times, known leap-day formatting and both zero and nonzero
  timezone bias. Original locale date formatting semantics are retained.
- --preferences implies --env and --interpreter, and --workspace implies
  --preferences. NativeLinPreferences tests original registry writes,
  overwrite/unchanged values, string/integer/boolean/list reads, UTF-8 HOME,
  persisted language on new process startup, reflected appStartupProcedure
  (NativePrefStartup), small read buffer rejection, C fallback and date
  formatting. The test sets only the QEMU guest HOME via QEMU_SET_ENV
  because the host wrapper needs its own HOME to find the sysroot. On
  native Darwin it sets HOME directly. The workspace starter loads
  LinRegistry before LinFonts and LinDates/LinLang after LinFonts, using a
  separate isolated HOME. Preserve the existing non-GUI bootstrap tests.
  Physical Quartz/locale and complete LinInit startup are pending.

- The shared original LinGui message-box policy is exported with fixed
  GTK2/GLib calls; the native resolver owns library loading and signal
  handling. Preserve literal markup escaping, UTF-8 title ownership,
  original response mapping, and graceful failure when GTK initialization
  is unavailable. NativeLinGui drives real startup message dialogs before
  loading Fonts or the document framework. --gui runs this witness and
  --workspace implies it; the workspace startup calls LinGui.Start
  before StdInterpreter. The native Kernel has no legacy LinKernel
  SetMsgBoxProc hook: emergency trap messages still use the existing
  native runtime path. Do not claim full LinInit or LinConfig startup.
  The recovered preferences patch passed --preferences under QEMU 10.0.13.
  The combined --workspace --loop --clipboard regression (including
  --preferences and --gui) passed with real GTK2/Xvfb at two independent
  ARM64 mappings. The existing GDK large-window warning and intentional
  chooser assertion remain. No ARM64 compiler changes were necessary.

- Original LinConsole is exported together with the unmodified System
  Console interface. DarwinConsoleNative uses LP64 libc stream handles,
  fixed-prototype fgets/fwrite/fflush and duplicated stdin/stdout
  descriptors (CLOSE must not close the process descriptors). Preserve
  the original ReadLn/WriteStr/WriteChar/WriteLn contracts and Utf
  conversions. Output chunks reserve three bytes per CHAR plus the
  terminator; never use user text as a printf format. --console compares
  redirected output byte-for-byte for UTF-8, newline, unterminated final
  line, EOF, percent signs and multibyte chunk boundaries, including
  dispatch after GC. --workspace implies --console and loads LinConsole
  immediately after LinGui, before StdInterpreter. The current witness
  does not test arbitrary malformed input or interactive terminal use.
  QEMU 10.0.13 passed --console and the combined --workspace --loop
  --clipboard regression, including the two independently mapped
  workspace startup runs. No compiler rebuild was required for this
  stage; the existing self-hosted backend compiled all new modules.

- The shared raster foundation now exports original StdRasters, StdInflate,
  StdRastersPng and LinGdkPixbuf. Replace x86 SwapRB with portable CP
  bit composition; build a signed high byte before ASH(...,24) for PNG
  CRC words and RGBA pixels, rather than disabling overflow checks.
  Preserve the original signature/CRC checks and software decoder.
  The GdkPixbuf resolver alias supports BBCP_GDK_PIXBUF_LIBRARY, resolving
  the platform soname without embedding a Linux filename in native OCF.
  Raw byte and GError** arguments use explicit addresses, gsize is LP64.
  --pixbuf verifies a 2x1 RGBA PNG with DPI metadata, native scaling,
  integer Cairo ARGB readback, invalid native image errors, and GC after
  g_bytes_new copies the raw data. The same fixture verifies the
  original software PNG scan/decode and channel-swapped nearest scaling.
  Both witnesses pass on QEMU 10.0.13 at two independent mappings.
  Combined --workspace --loop --clipboard --pixbuf (native Pixbuf
  witness) passed under GTK2/Xvfb. LinRastersPng installation, raster
  serialization and rendering via LinPorts/LinPrintPorts remain pending;
  no dummy print port or raster directory is installed.

- LinPrintPorts is exported from the original shared Lin/Mod/PrintPorts.odc.
  Its Cairo/Pango print rider retains its existing virtual methods and color
  encoding. Use fixed-prototype cairo_curve_to and tagged open-array
  arguments for the copied text prefixes; explicitly NUL-terminate them.
  --printports exercises the original rider using GTK-initialized fonts;
  --headless-printports uses the existing isolated PangoCairo font fixture.
  QEMU 10.0.13 passed --headless-printports --pixbuf at two independent
  mappings, covering clipping, RGB, line/oval/Bezier, ANSI/Unicode text,
  character index/position and GC, plus both raster decoder witnesses.
  Xvfb could not open its display sockets in this session; no full GTK
  workspace regression or physical printer/Quartz execution is claimed.
  LinRastersPng installation and LinPrinters remain pending.

- LinRastersPng now exports the original GdkPixbuf-backed raster directory.
  Retain original StdRasters storage format, real GBytes ownership and
  typed Raster finalization. Pass explicit raw buffer and GError addresses,
  parse bounded ASCII DPI metadata without a fabricated CP array descriptor,
  and use the original LinPorts drawable abstraction. Release temporary
  scaled pixbufs when all four cache entries are occupied; clamp scaled
  dimensions to at least one pixel. Preserve the print rider's clip/transform.
  --headless-rasters passed QEMU 10.0.13 at two separate mappings, including
  directory registration, DPI, deep-copy and Stores round trip, RGBA
  print pixels and clipping, GC, and previous PNG/print/port witnesses.
  --rasters additionally compiles a real screen-pixmap/cache witness;
  execution remains pending because Xvfb cannot bind display sockets here.
  No physical printer or complete GTK workspace execution is claimed.

- Original LinPrinters and LinGtk2Print now export to native ARM64 using
  the gtk2 resolver alias and fixed-prototype GLib, GTK and Cairo calls.
  Preserve the original printer directory, StdDialog hook, page ranges,
  temporary PDF/rename flow, trap-cleaner stack and native send callback.
  Use the existing LP64 libc close interface, bounded UTF-8 printer-name
  copy and explicit temporary-file suffix construction.
  --headless-printers passed QEMU 10.0.13 at two independent mappings:
  installed directory/hook, active-dialog guard, page orientation and
  dimensions, direct PDF job, two pages and abort cleanup. The independent
  PDF checker handles plain dictionaries and Cairo 1.18 compressed object
  streams, checks landscape/portrait MediaBoxes and absence of residual
  temporary files. Poppler independently decoded two A4 pages and text.
  The existing headless GDK screen warnings are expected; graphical
  dialogs, printer selection, actual submission/callback and Quartz
  availability of the original GTK Unix-print symbols remain unverified.
  No physical printing or full LinInit startup is claimed.

- LinConfig exports unchanged from original Lin/Mod/Config.odc; SetupBefore
  installs the actual PNG raster and printer directories, SetupAfter is
  intentionally empty. LinInitConfig factors the original LinInit config
  selection/order into a separately callable phase: scan loaded modules for
  the typed appConfigProcedure variable, fall back to StdConfig.Setup, and
  call LinConfig.SetupBefore, the selected command, then SetupAfter through
  the actual StdInterpreter. Use Kernel.GetModName to decode the UTF-8
  module name and materialize the error message rather than dynamic string
  concatenation. Preserve the original handling of Dialog.Call results.
  --rebuild --headless-config passed QEMU 10.0.13 at two independent
  mappings after two native compiler relinks and stable backend OSF:
  default selection, wrong-type rejection, override execution, original
  directory installation before custom setup, active printer hook, abort
  cleanup and post-configuration GC, plus all preceding printer/raster
  and interpreter regressions. --config uses the same configuration phase
  around the real StdConfig.Setup workspace; NativeStdConfig and its new
  startup command compiled via QEMU against the previous workspace image,
  but the actual GTK windowed test remains pending. No complete LinInit
  module-level startup or Apple Quartz execution is claimed.

- LinInit now exports the original module initialization, clipboard and
  guarded-close hooks, debug-module fallback, LinInitConfig phase, GLib
  idle source, Loop.Start and Kernel.Quit. LinGuiStart initializes GTK
  before the original font/port dependencies; correct the original
  StdStdCFrames import to StdCFrames and pass a native callback address to
  g_timeout_add. Remove the idle source on orderly exit.
  --headless-init compiled the production startup and executed the
  isolated headless variant with the original Loop, real GLib timers,
  application config override, platform hooks/directories, immediate
  action, no-window exit guard and CLOSE witness at two independent
  ARM64 QEMU mappings. Prior interpreter, preferences, printing, raster,
  clipboard and event-loop regressions ran as part of the same suite.
  Xvfb could not bind display sockets. --init is the graphical variant;
  neither physical Quartz nor the default interactive LinInit window
  lifecycle is claimed verified. Headless substitutions are test-only.

- Standalone application candidate: `Dev/Arm64/build-application` builds a
  signed ARM64 macOS app using the direct compiler Mach-O and the original
  LinInit dynamic startup. The native LaunchServices launcher initializes
  a content-versioned writable resource root under Application Support,
  not the signed bundle. Packaging copies native Code/Sym and original
  ODC resources, excludes Native test code, and audits Mach-O signature
  hashes. The external GTK2 Quartz dependencies are not bundled; the
  resolver searches common installation prefixes for unqualified names.
  DevGuiCompile exposes a native compile command using the original CPV
  backend and GTK chooser. The compiler helper and its loaded output
  passed two QEMU mappings; actual chooser, native app signing, full
  workspace startup and interactive shutdown require Apple Silicon
  validation. Optional resource-driven menu modules remain unported.

- Native editor compiler migration: `Check/DarwinArm64/run-native-editor-compiler
  /path/to/prepared-application-image` extends the prepared DevCPM with
  bounded character-array input and its existing diagnostic table API.
  DevCPVarm64 reuses the same parser, allocator, emitter and output
  registration for file and live-model input. Rebuild and relink twice;
  compare both extended OSFs after restarting with the new compiler.
  DevCompiler.Compile, CompileText, CompileSelection and CompileAndUnload
  use the actual TextModels reader (one model position per character/view)
  and report frontend diagnostic offsets in the original document.
  Selection input is bounded; embedded views become spaces, not deleted
  characters. Never close a lazily read ODC's backing file while the
  imported model still needs it. Test sources and generated OCFs stay
  outside the packaged production image. Legacy seed backends without the
  extended CPM interface retain the old file-only preparation.
  Native editor-compiler QEMU witness covers a bounded selection with
  Unicode and an embedded view, a known absolute error position of 48,
  failed object output, recovery, and compilation/execution from an
  unsaved edit to a real imported ODC. GUI focus/caret behavior needs a
  physical display. Non-default CompileOpt switches, DevMarkers,
  CompileModuleList, CompileThis, MakeList and CompileSubs are pending.

- Original StdTextConv is prepared by `Dev/Arm64/export-std-textconv.py`.
  The ODC exporter accepts a single final NUL only with an explicit option
  for this original document; all other source extraction remains strict.
  The converter retains the original Windows and DOS character tables,
  tab text, UTF-16 BOM/byte order, hex layout, UTF-8 BOM and CR/LF policy,
  and the original '?' replacement for supplementary Unicode code points.
  Reject overlong/surrogate/out-of-range UTF-8 encodings and truncated or
  invalid continuation sequences using the original Windows-text fallback.
  Ignore an unpaired final UTF-16 byte rather than inventing a character.
  StdTextConv.Install registers the original text converters plus the
  explicit UTF-8 .cp association; StdConfig calls that same phase.
  `Check/DarwinArm64/run-native-textconv /path/to/prepared-editor-image`
  compiles production StdTextConv/StdConfig and runs isolated witnesses at
  both QEMU mappings. The witness uses LinDialogPaths.FindConverter and
  the actual reflective Converters.Import/Export, compiles the imported
  model via DevCompiler, loads and executes its OCF, compares the .cp
  export byte-for-byte, and collects. No test files enter the application.
  Interactive chooser/Save As and physical Quartz remain pending.

- Original DevMarkers is exported by export-dev-markers.py without changing
  the original ODC or diagnostic resource. Preserve graphical drawing,
  sizing, mode changes, nonpersistent markers and original navigation.
  Guard missing windows/focus and prevent toggling a different document.
  The native CompileRange removes stale markers using the original clean
  modification API, adjusts both selection boundaries, retains unrelated
  embedded views and inserts diagnostics accounting for previous positions.
  The 64-entry offset array matches the existing CPM diagnostic bound.
  CompileText and CompileSelection call ShowFirstError on failure.
  Run Check/DarwinArm64/run-native-markers with a prepared textconv image;
  it uses the actual StdDialog/StdWindows resource import, a headless
  status reporter, and isolated editor/text conversion witnesses. Physical
  marker drawing, tracking and focus navigation require the Quartz test.

- Native module-list and subsystem build commands now use the original
  Controls and DevCommanders ODC exports (no source changes), the existing
  Librarian lookup, registered document/plain-text converters and live
  view hook. CompileNamed, CompileList, CompileThis, CompileModuleList and
  InitLogMarks preserve compiler diagnostics and stop at the first failure.
  Validate a bounded list in full before starting compilation. Unsupported
  legacy suffix flags and selector syntax must be rejected, not ignored.
  Use explicit converter type when resolving already open CP documents.
  BuildList scans actual module headers via DevCPM.InitText/DevCPS, closes
  the scanner before traversing dependencies, and topologically orders
  explicit subsystem source names. Fail on a cycle, malformed/mismatched
  header or missing dependency within a requested subsystem; dependencies
  outside those subsystems use the existing symbol files when compiled.
  MakeList and CompileSubs consume the original DevCommanders parameter
  once. Wildcard/variant selectors and compiler options remain pending.
  Run Check/DarwinArm64/run-native-modulelist with a prepared markers image.
  Keep production images separate from all fixture sources, OCFs and OSFs.
  Physical focus/selection, commander clicking, control rendering and
  MakeList auxiliary-window display still require a graphical test.

- Native editor compiler options use the original option numbers where
  meaningful: one ! omits runtime ASSERT conditionals (AST subcl=assertfn),
  matching CPVamd64; constant-folded unconditional traps and all HALT /
  implicit checks remain emitted. Each compilation explicitly resets
  options; never disable default assertions to make a regression pass.
  ---- is symbol-only, allocating and exporting OSF without OCF generation;
  it does not delete an existing OCF. $ enables the existing CPM Oberon
  language mode; ? displays success diagnostics where the frontend emits
  them, without inventing new hint analysis. Partial - (reference/source
  metadata is not yet generated), +, !! and @ are explicitly rejected.
  The native prepared backend exposes CompileTextOptions; old headless
  seeds without InitText keep the file-only interface. Recompile and
  relink twice and compare the extended backend OSF before editor tests.
- Original DevSelectors exports unchanged. Validate all per-module flags
  and selector pairs before compiling any list entry, and apply the real
  ChangeTo operation to the source model before compiling. Subsystem +
  selects non-base subsystems and * selects all named subsystems with Mod
  directories (original exclusions); @variant chooses matching __variant
  filenames with unsuffixed fallback, rejects competing matching variants,
  and keeps the declared logical module name for dependency ordering.
  No variant filter means unsuffixed sources only. Explicit selected
  subsystem missing dependencies remain errors.
- Check/DarwinArm64/run-native-options takes a prepared modulelist image,
  regenerates/relinks the compiler twice and runs NativeOptions and prior
  editor/module-list/converter witnesses in separate writable trees.
  The marker/modulelist runners delegate to the current full suite so
  their previous seeds can upgrade the required compiler API instead of
  using stale symbols. Physical selector tracking, CompileOpt commands
  and graphical build-list interaction remain unverified.

- ARM64 OCF debug references use the original DevCPE delta encoding and
  procedure end/name records. Collect debug events in code emission order,
  rather than AST declaration order; replay alongside GenWord so DevCPE.pc
  equals each recorded instruction offset. No instruction or loader ABI
  change. Statement positions are the parser's character offsets; synthetic
  prologues/epilogues and individual expression instructions are not mapped
  independently. BEGIN and CLOSE have their own procedure records.
  NativeDebugRefs in run-native-options uses Kernel.GetRefProc and
  Kernel.SourcePos on a dynamically loaded module and locates the real
  instruction encoding of HALT(77). Procedure records identify lexical
  owners and the declared receiver type, such as `Receiver.Step.Leaf`.
  Keep the longest complete suffix that fits the existing reference name
  buffer. Metadata option flags remain pending.

- ARM64 hardware trap reports snapshot up to 64 frame PCs and frame
  addresses inside the active protected call before siglongjmp. The
  Kernel resolves the saved PCs with the original OCF reference reader
  and does not dereference saved frame addresses. Reject nonascending
  or out-of-stack links and report a truncated snapshot explicitly.
  Keep signal handlers free of heap allocation and Component Pascal
  callbacks. Software traps keep the original live-stack walk.
  Rebuild and relink a pre-snapshot command image with
  `Check/DarwinArm64/run-native-language --require-trap-stack
  --rebuild-trap-runtime path/to/prepared/Kernel.cp path/to/candidate.app`.
  The Kernel, foreign declarations and platform hooks must be rebuilt
  together. The QEMU test requires three exact source locations and
  successful trap recovery at both mappings. `run-native-trap` checks
  the frame limit, cyclic links and out-of-scope signals. The snapshot
  does not expose local variables or make the saved stack live again.
  `Kernel.GetTrapFrame` provides module/procedure names and source offsets
  while the hardware trap is being reported, including inside the viewer's
  protected call. Report an unavailable snapshot for a nested software
  trap, and restore the outer snapshot when that call returns.

- The ARM64 `StdDebug` export keeps the original trap title, text view,
  and deferred window opening. Use `Kernel.GetTrapFrame` while reporting
  to build the model. Open the window under a protected call with the
  trap guard set until reporting any opening failure has finished.
  Run `run-native-language` with `--std-debug` and the rebuilt runtime
  against the prepared debug-refs application for the text-model and
  recovery checks. Use `--std-debug-window` for the actual GTK window.
  The shared ARM64 StdWindows export converts scrollbar thickness from
  document units to pixels when sizing a window. The GTK witness checks
  the resulting window against the screen dimensions.

- ARM64 procedure reference records include primitive scalars, pointers,
  procedure variables, one-dimensional fixed scalar arrays and tagged records.
  Use CPE's existing Var and VarPar records with offsets relative to the
  allocator's actual FP base. Emit tagged-pointer and aggregate records
  when the loaded StdLoader supports packed descriptor fixups.
  The loader permits an unaligned absolute write only at a descriptor slot
  found by parsing the bounded OCF reference table. Keep the existing size,
  alignment and sentinel checks elsewhere. The Kernel reads the full LP64
  descriptor address. Use `--rebuild-debug-loader` with the prepared
  `Loader.cp` and `--rebuild-debug-compiler` to test packed records, then
  repeat with the legacy loader to check the bootstrap path. Open arrays
  and nested aggregates remain pending.

- The ARM64 hardware trap snapshot copies up to 1024 bytes below each
  validated generated-code frame pointer, with an 8192-byte budget per
  trap. The signal handler uses preallocated storage. The Kernel reads
  value bits through bounded FP-relative offsets and suppresses values
  before the first source reference. The viewer formats values during
  reporting and queues the resulting text for later display. An indirect
  VAR address is a lookup key into the same snapshot. Require a whole
  value in the requesting frame or a caller's frame and read the copy.
  Display captured pointer and procedure values as NIL or hexadecimal.
  For fixed arrays, use the descriptor's declared length and element width.
  The viewer previews up to eight elements and leaves uncaptured elements
  unavailable. Reads through VAR arrays use the saved base plus the
  element displacement as a key into the same snapshot.
  For tagged records, preview up to eight scalar fields from the declared
  type's field directories, with inherited fields first. Apply the same
  snapshot displacement check to each field and keep its name when the
  bytes are unavailable.
  Never dereference a saved address. Run the native trap test for byte
  limits and address lookup, and the language runner with
  `--rebuild-debug-compiler --std-debug-window` for rendered values.

- Build the Apple Silicon application with `Dev/Arm64/build-release
  [--smoke] [--work DIR] /absolute/path/BlackBox.app`. It starts from the
  pristine text-interaction archive and must run `run-native-windows` before
  `build-application`: the seed's scanner still does a checked CHAR to
  SHORTCHAR narrowing (BRK 134 on literals mixing Latin-1 and wider
  characters). Do not start from an older candidate `.app`; those carry no
  GUI sources and cannot be rebuilt. The launcher runs from the writable
  copy `~/Library/Application Support/BBCP/<image-id>`, created once from
  `Contents/Resources/BlackBox`; image-id is a digest of the seed files plus
  `bbcp-command.macho`, and `BUILD-INFO` is added after it is computed.
  A changed resource with an unchanged ID needs the workspace deleted by hand.
  On macOS the test helpers' `run` function drops its first (mapping)
  argument; do not pass `0` when invoking `bbcp-command.macho` directly.
- Hardened Runtime: `Check/DarwinArm64/run-hardened-runtime APP [--gui]`
  signs a copy with `--options runtime` and
  `Dev/Arm64/hardened-runtime.entitlements`. Verified entitlements:
  `disable-library-validation` (external GTK dylibs, or any ad-hoc bundle;
  without it dyld rejects even the bundle's own dylib) and
  `allow-unsigned-executable-memory` (libffi closures used by GTK callbacks
  are killed with "Code Signature Invalid / Invalid Page" when libffi has a
  regular codesign signature or is Apple's system libffi; it passed earlier
  only because Homebrew's libffi is linker-signed). `allow-jit` does not help.
  The loader's anonymous mmap RW then mprotect RX in `platform.c` and
  `bootimage.c` needs neither; keep that W^X sequence and never map RWX.
- GTK bundling: `Dev/Arm64/bundle-gtk APP [--identity ID]` (or
  `build-release --bundle-gtk`) copies the Homebrew dylib closure to
  Contents/Frameworks, rewrites to @rpath, adds Resources/gtk data, signs
  everything and audits for host paths; `launch-app.c` points BBCP_*,
  GTK_* and fontconfig variables at the bundle when Contents/Frameworks
  exists. It must run after `build-application --finish`, which rebuilds the
  launcher and kernel dylib. Do not modify or re-sign libffi casually: test
  closures under Hardened Runtime after any change. Verify with
  `Check/DarwinArm64/run-bundled-app APP` (no host paths, runtime flag,
  compile-and-run, GUI launch maps only bundled dylibs). Developer ID,
  notarization, quarantine/Gatekeeper and a Homebrew-free Mac are untested;
  never claim a notarized or clean-machine bundle without testing it.
- `x IN s` is FALSE, not a trap, for x outside 0..31 (frameworks use
  `mode = none = -1`); only INCL/EXCL range-trap. An OCF keeps the code
  generation of the compiler that produced it, so after any backend change
  `build-release` must recompile every production module
  (`Dev/Arm64/recompile-image`, fixed point on OSF/OCF with the embedded
  compile-time stamp masked) before packaging. Guard with `NativeSetIn`
  (in run-native-language) and `Check/DarwinArm64/run-native-text-click APP`.

- Original framework modules beyond the earlier adapted stages are ported by
  `Dev/Arm64/port-original-modules.py` (exports unchanged ODC text; the few
  textual adaptations live in its `ADAPT` table and must match once). Keep
  `StdStdCFrames` imported by LinInit: without it `StdCFrames.dir` is NIL and
  every dialog control traps. The backend supports `a + b` string assignment,
  `x$` actuals for fixed and open character-array formals and REAL MIN/MAX;
  traps on destination overflow are 202. Do not replace a failing original
  module with a stub; add it to `PENDING` with the reason. Package only
  subsystems whose menus have code (`check-menu-commands.py` runs in
  `build-release`); run `run-native-menu-commands APP` on a display. DevDebug
  must not install its own trap viewer on ARM64.
- Comm and Paket: `CommTCP__Lin`/`CommV24__Lin` come from the original Linux
  ODCs through `VARIANTS` in `port-original-modules.py`, bound to
  `Darwin/Mod/{NetLib,NetExt,NetIoctl,SerialLib}.cp` (Darwin errno/constants,
  `SO_NOSIGPIPE`, LP64 `addrinfo`/`termios`). `ioctl` and `open` are variadic:
  use the fixed `bbcp_net_ioctl` helper and the two-argument `open`; do not
  copy Linux values. Run `Check/DarwinArm64/run-native-comm APP`.
- Sql: the original Sql modules compile unchanged; drivers are
  `Darwin/Mod/{SqliteLib,OdbcLib,SqlMemTable,SqlSqlite,SqlOdbc}.cp` (compiled by
  `port-original-modules.py` after SqlDrivers). Library aliases `sqlite3` and
  `iodbc` are in `foreign.c`. `SYSTEM.THISARRAY` as an open-array actual is
  supported. Run `Check/DarwinArm64/run-native-sql APP` (SQLite plus the
  ODBC driver manager with the `odbc-fixture.c` driver) and
  `run-native-paket-http APP` (loopback server; never bind port 80).

- The original editor arithmetic-check option `+` controls integer overflow
  and narrowing checks (AMD64 CPC.achk = 1). ARM64 editor compilation uses
  original modular integer behavior by default; strict headless `compile`
  remains unchanged; `CompileOCFOptions` with `editorOptions` selects the
  original editor mode.
  Never use compatibility mode to bypass pointer, index, allocation or GC
  invariants. `Check/DarwinArm64/run-native-o7` checks the user's original O7
  archive, both mappings, output bytes and strict/compatibility arithmetic.

- Run `Check/DarwinArm64/run-native-o7 --full IMAGE O7.zip` for both
  Micro/Docu/Quick-Start compiler lists: clean trees, alternate QEMU
  mappings, both target orders and warm rebuilds. Keep O7 sources
  unmodified and externally supplied. Validate the symbol and object
  structures and compare output bytes. `Files.ask` permits replacing
  ordinary writable files (as in LinFiles); no retry/cancel UI exists
  in DarwinBootFiles, so protected destinations must still return errors.

- DarwinPlatform.Start must protect and restart the original Loop after a
  recoverable trap (normal return exits). Register the trusted statically
  linked CP module ranges as well as the dynamic RX loader ranges; do not
  recover arbitrary foreign code or out-of-scope signals. Keep nested
  Kernel.Try and Services.Try recovery local. LinInitConfig.InstallDebug
  always initializes StdDebug even when DevDebug is present; without a
  viewer Kernel.HandleTrap calls FatalError. Rebuild DarwinPlatform,
  DarwinPlatformHooks, their foreign bindings and the linked Mach-O; a dylib
  replacement alone cannot fix this. Run run-native-loop-trap on the full
  rebuilt app, and run-native-o7 --expect-trap IMAGE O7.zip to deliberately
  reproduce and recover the original strict O7 arithmetic trap.

- ARM64 editor compiler logging uses the parsed module name and the OCF
  writer's byte counts (zero code/data for symbol-only or foreign
  interface translations). In automatic subsystem lists, retain the
  physical source name for compilation and dependency-order by the
  declared MODULE name. A canonical source (including its selected
  __variant) follows other files declaring that module and precedes
  importers; a lone noncanonical source is valid. Multiple noncanonical
  providers without a canonical source require explicit source selection.
  Run run-native-options and run-native-o7 --alias IMAGE O7.zip.
