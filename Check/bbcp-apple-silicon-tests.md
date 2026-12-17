# BBCP ARM64 — physical Apple Silicon test runbook

Run from the root of the BBCP `64bit` checkout on native arm64 macOS.
The graphical checks use GTK2/Quartz in a logged-in desktop session.
The hardware trap batch below runs from Terminal using the checked-in
system seed and debug-reference candidate.

## Preparation

- [ ] Confirm the checkout is current and `uname -m` prints `arm64`.
- [ ] Use a logged-in graphical session, not SSH without a graphical login.
- [ ] Ensure Homebrew GTK2/Quartz, Pango, Cairo, GLib, libffi and Apple
  command-line tools are available. Keep the working GTK/GObject/GLib
  environment variables if your installation requires them (the corrected
  loader derives GDK from GTK). Do not replace Quartz with X11.
- [ ] Capture the following commands' full stdout and stderr, including
  compiler diagnostics, GTK warnings and any trap report.
- [ ] Use a distinct test directory rather than overwriting a working image.

## One batch run from the original foundation archive

The complete prerequisite chain is needed only for a fresh extraction.
The following shell block stops after a failed step and saves the transcript.
The GTK test runner must use `--rebuild` because the original archive's
compiler predates the newer ARM64 foreign ABI and callback support.

```bash
(
  set -e
  set -o pipefail
  test "$(uname -m)" = arm64
  test "$(uname -s)" = Darwin
  check_dir=$(mktemp -d "$PWD/apple-silicon-check.XXXXXX")
  tar xf Check/bbcp-arm64-native-foundation-image.tar.gz -C "$check_dir"
  image="$check_dir/foundation-image"
  printf 'Test directory: %s\n' "$check_dir"
  (
    set -e
    sw_vers
    Check/DarwinArm64/run-native-document-foundation "$image"
    Check/DarwinArm64/run-native-stores "$image"
    Check/DarwinArm64/run-native-meta "$image"
    Check/DarwinArm64/run-native-text "$image"
    Check/DarwinArm64/run-native-windows "$image"
    Check/DarwinArm64/run-native-lin-gtk "$image" --rebuild --env --dialog-paths --dialog-loc --chooser --dialog-hooks --messages --processes --menus --workspace --interpreter --preferences --gui --console --init
  ) 2>&1 | tee "$check_dir/apple-silicon-test.log"
)
```

If the image already has all document, text and shared window framework OCFs,
the shortened invocation is:

```bash
Check/DarwinArm64/run-native-lin-gtk foundation-image --rebuild --env --dialog-paths --dialog-loc --chooser --dialog-hooks --messages --processes --menus --workspace --interpreter --preferences --gui --console --init
```

## Expected results and physical observations

| Test | Expected result | Physical status |
| --- | --- | --- |
| Shared PNG raster foundation | Original software decoder and GdkPixbuf RGBA, scaling, DPI, Cairo readback and GC | New physical check |
| Original LinConsole | Redirected UTF-8 stdin/stdout, byte-for-byte output, EOF and GC | New physical check |
| Original LinGui | Shared GTK2 initialization, startup message title, literal markup and response mapping | New physical check |
| Shared GTK2 interface ABI | LP64 offsets, real GLib/Pango/Cairo calls OK | Previously passed on Apple Silicon |
| Original LinEnv | Native BootInfo, option precedence, Unicode, truncation and Dialog parameter hook OK | New physical check |
| Original LinDialog paths | Root/relative path split, truncation rejection and converter lookup OK | New physical check |
| Original LinDialog locator hooks | Absolute/relative locators, rejection, GC and native Files roundtrip OK | New physical check |
| Original LinDialog chooser | Real modal open/save/accented save/folder/cancel and native Files roundtrip OK | New physical check |
| Original LinDialog framework hooks | Protected constructor recovery, Views open/register/cancel and deferred StdCmds actions | New physical check |
| Original LinDialog messages and selection | Literal message text, real confirmation buttons, dirty-close, color and font OK | New physical check |
| Original LinDialog external processes | Shell, UTF-8/CR, child reaping and deferred callbacks across GC | New physical check |
| Integrated LinDialog | Unix hooks installed together, GTK beep and message/selection | New physical check |
| Original StdMenus | Directory, main line, shortcut lookup, reflective command and status sink | New physical check |
| Original menu resources | Actual ODC converter, explicit and wildcard includes, Ctrl+N, Ctrl+D and F2 lookup | New physical check |
| Original StdConfig | Visible GTK tiled workspace, log window, menu/status setup, event processing and GC | New physical check |
| Original StdInterpreter | Parameterized numeric/boolean/string commands, sequences, rejection and diagnostic text | New physical check |
| Equivalent pointer arrays | IN/VAR/value snapshots with GC; incompatible record-pointer array rejected | New physical check |
| Parameterized menu | Original guard and command dispatch via StdInterpreter | New physical check |
| StdColorDialog | Original startup registers and opens asynchronous color-action view | New physical check |
| Original LinRegistry | Persistent typed preferences, UTF-8 HOME, startup-command discovery and bounded reads | New physical check |
| Original LinLang | Locale parsing, persisted language across processes, C fallback | New physical check |
| Original LinDates | LP64 struct tm, local/UTC dates, timezone bias, date/time formatting | New physical check |
| Original Loop | Timer, immediate/scheduled actions, validation and exit OK | Previously passed on Apple Silicon |
| GTK signal callbacks | Typed callbacks, full-width data, handler IDs, block/unblock/disconnect, GC OK | Previously passed on Apple Silicon |
| Original LinFonts | Directory, cache, ANSI/Unicode shaping, metrics and Pango strings OK | Previously passed on Apple Silicon |
| Original LinPorts | Offscreen pixmap clipping, shapes, drawing, text, save/restore/scroll OK | Previously passed on Apple Silicon |
| Original LinMechanisms | Focus/selection cursor geometry, fixed-size views, GC OK | New physical check |
| GTK window signal | Expose callback and visible drawing | Previously passed on Apple Silicon; repeat |
| Original LinBackends | Directory, GTK window, document expose and close OK | Previously passed on Apple Silicon; repeat |
| Original LinClipboard | Text export, UTF-8, escaped Unicode, snapshot, clear and LP64 selection data OK | New physical check |

For the Quartz drawing checks, inspect the actual window presentation during
the test. Do not treat GdkImage or pixbuf pixel reads of an on-screen Quartz
window as proof of incorrect rendering: the earlier direct C reference also
returned zero on the LG UltraFine screen. Offscreen pixmap reads are the
pixel oracle. Window presentation and pixel readback are separate checks.

The clipboard conversion fixture does not change the system clipboard.
It allocates and frees a real GTK selection-data buffer, verifies the
interface layout, invokes the original clipboard hook installation, and
checks Unicode and line-ending conversion, then retains a deep-copy snapshot
after deleting the source text, generates selection data and clears the snapshot.
It does not assert cross-application
clipboard ownership/paste (that needs a real interactive clipboard test).

The chooser fixture opens five real GTK2 dialogs and automatically responds
through a GLib timer. No file is written; the open selection reads Kernel.cp,
and the save tests only return the proposed filename. Closing the dialog
manually before its automatic response may fail the regression.
The framework-hook fixture deliberately triggers an assertion inside the
protected chooser constructor. A trap report followed by
"Chooser SafeAction construction recovery OK" is expected, not a failure.
The fixture then opens and cancels further real modal dialogs; it uses a
test Views.ViewHook for file-read and register callbacks (no file writes),
and exercises the actual non-Windows StdCmds.OpenDialog cancel path.

The message fixture automatically responds to real informational,
confirmation, dirty-window, color and font dialogs. It verifies the literal
GTK label text and the actual response buttons (including explicit Cancel).
It tests StdCmds guarded close with cancel and discard, not a real save.
The color and font dialogs accept the current selection and cancel; no
external document is written.

The external-process regression runs short shell commands and checks a temporary
UTF-8 output file. It verifies deferred callbacks after garbage collection,
including a nonzero child exit. On macOS, separately exercise
`Dialog.OpenExternal` with a harmless existing local file; it should invoke
`/usr/bin/open` without shell expansion. On Linux the test substitutes a
temporary xdg-open script to validate the argument without launching an app.
The integrated message witness calls Dialog.Beep; listen for the system beep
if enabled.

The menu witness installs the original StdMenus directory, builds a small
File menu, constructs its main-line view, resolves Ctrl+R, invokes a
parameterless Component Pascal command and submits a mapped status message.
It does not open the full BlackBox application or test interactive menus.

The workspace witness uses an isolated copy of the image and the original
repository Menus.odc files (including subsystem includes). It does not
overwrite a local user's menu resources. It imports them through the real
StdDocuments converter and exercises StdMenuTool.UpdateAllMenus.
The final test calls original StdConfig.Setup, lets the GTK workspace draw,
runs scheduled services and validation, and checks that the root grid and
GTK window remain valid after GC. Expect two framework windows (the tiled
workspace and log). The short batch witness exits automatically.
The LinGui witness opens five startup message boxes before the document framework
is initialized and responds automatically. The workspace startup uses LinGui.Init
through LinGui.Start. Kernel emergency trap presentation is not yet connected.
The --pixbuf regression exercises the original shared software PNG decoder
and GdkPixbuf on an embedded two-pixel RGBA image, including DPI and Cairo
offscreen readback. It does not install LinRastersPng or exercise printers.
If GdkPixbuf is not found, set BBCP_GDK_PIXBUF_LIBRARY to its installed dylib.
The LinConsole witness uses redirected input/output and checks the original
Console dispatch, newline and EOF semantics, literal percent signs, and
three-byte UTF-8 output across chunk boundaries. No terminal input is needed.
The workspace startup loads LinConsole immediately after LinGui.
The workspace startup now loads the original StdInterpreter before fonts
and GUI modules. It loads LinRegistry before fonts and LinDates/LinLang
after fonts. The preference regression and the workspace test use separate
temporary HOME directories; no user registry file is read or modified.
The original registry path is HOME/.BlackBox/registry for the regression.
The test selects a UTF-8 HOME path, writes typed values and reads them in
new processes. Dates use the C locale and UTC0/EST5 test timezones.
StdConfig.Setup installs the original StdColorDialog
hook; the witness opens the asynchronous color-action view. It does not
select a color interactively. StdFilesBrowser.SetupPlaces is still absent;
the original interpreter honors the empty error message used by StdConfig
for this optional command. This is not full LinInit startup.
The incompatible-pointer-array compilation deliberately fails with
compiler diagnostic 66. This is an expected negative regression.

## Still to verify when interactive BlackBox startup is available

These are not covered simply by a successful batch run:

- [ ] Draw and erase actual focus/selection borders on a live document.
- [ ] Drag all resize handles and verify minimum/maximum size constraints.
- [ ] Drag-and-drop and pick between real documents; verify cancellation.
- [ ] Copy and paste styled text and native embedded BlackBox views;
  paste accented text and multiple lines from another macOS application;
  copy native text back into that application.
- [ ] Verify clipboard owner loss clears the local copied view, and test
  clipboard behavior after closing the first clipboard-owner window.
- [ ] Exercise platform dialogs, registry, menus and full application startup
  as their ports become available.
- [ ] Original Linux PopUpAndSelect remains a TODO; do not treat this as a
  macOS-specific regression.

## Reporting

Send the complete apple-silicon-test.log. If a physical test traps, include the last
printed stage and LLDB trap address/backtrace if available; if the display
looks wrong, attach a screenshot. A QEMU pass verifies the native ARM64
compiler and Linux GTK2 code paths but is not proof of Quartz presentation.

The --printports witness uses the original LinPrintPorts rider on a Cairo
ARGB32 image surface. It checks pixel colors and clipping, line/oval/Bezier
drawing, character position/index round trips, ANSI/Unicode text, and GC.
No print dialog or physical printer is needed. --headless-printports uses
the test-only PangoCairo font map instead of the GTK display.

--rasters includes --pixbuf and --printports and installs the original
LinRastersPng directory. It tests the deep-copy raster model through Stores
serialization, DPI, RGBA compositing and clipping, then runs an independent
screen-pixmap witness across seven target resolutions (four cached scales
and overflow). --headless-rasters omits the screen-pixmap witness and uses
the isolated offscreen font fixture. The graphical screen witness is pending
physical execution; no print job is sent.

--printers includes --rasters and runs a native LinPrinters direct-output
job, checking the directory and print hook, portrait/landscape page setup,
two rendered PDF pages (including text), and abort cleanup. It generates
and inspects temporary PDF files inside the test image and sends no jobs
to a physical printer. --headless-printers runs the same direct-PDF check
with the isolated PangoCairo fonts and skips real display tests.
The existing Unix GTK print-dialog, selected-printer and asynchronous
submission APIs must still be checked on the Homebrew Quartz build.
Do not count a successful direct-PDF job as a verified print-dialog/send
path. If the native loader reports a missing gtk_print_unix_dialog_* or
gtk_print_job_* symbol, record the exact name and the GTK2 library path.

--config exercises the original LinConfig.SetupBefore and SetupAfter
around StdConfig.Setup using LinInitConfig.Configure, which factors the
configuration-command selection/call phase from original LinInit.
It includes --printers and the graphical workspace checks. Without a
display, use --headless-config to verify the selector's default, wrong-type
rejection and application override with the real StdInterpreter and original
raster/printer directories. The headless command intentionally uses an
application configuration fixture rather than opening the StdConfig workspace.
The complete LinInit startup is covered by the following regression.

--init builds the production LinInit and LinGuiStart modules and runs a
bounded application-configuration witness through the original module
initializer, clipboard and guarded-close installation, configuration
phase, idle timer, Loop.Start, window validation, exit guard and
Kernel.Quit. It includes the previous graphical workspace checks.
--headless-init first compiles the production modules, then substitutes
the isolated headless GTK-start/event-iterator and font/port fixtures
in a temporary image only. The bounded witness is not the default
StdConfig interactive application. The original interactive startup and
Quartz window lifecycle still require a real graphical session.

### Standalone ARM64 application bundle (candidate)

From the repository root, using a prepared text-interaction image with the
original Windows foundation already built:

```sh
Dev/Arm64/build-application "$PWD/text-interaction-image" "$PWD/BlackBox.app"
open "$PWD/BlackBox.app"
```

The bundle requires an installed ARM64 GTK2 Quartz stack and its dependent
GLib, GObject, GdkPixbuf, Pango and Cairo libraries. Default resolution now
also checks /opt/homebrew/lib, /opt/local/lib and /usr/local/lib; explicit
BBCP_*_LIBRARY overrides are still supported when launched from Terminal.
Launch directly with BlackBox.app/Contents/MacOS/BlackBox to see diagnostics.
The original LinInit startup must open the StdConfig workspace and log.
Check that menus display, a text document opens and can be edited, and
closing the last window exits normally. No headless fixture is acceptable.

The launcher copies the sealed seed once into
~/Library/Application Support/BBCP/<image-id>, keeping compiler output and
changes outside the signed bundle. Reopening the same image must not discard
user modifications. In BlackBox command text execute DevGuiCompile.Compile,
select HelloArm64.cp in that directory, and execute DevHelloArm64.Run; expect
the successful compilation status and Hello ARM64 in the log. Confirm
Dev/Code/HelloArm64.ocf and Dev/Sym/HelloArm64.osf in the writable workspace.
The chooser and original DevCompiler menu integration are not yet verified.

For a transferred staged application (containing the direct Mach-O and
resource seed but not the native launcher or kernel dylib), finalize it
without rebuilding the CP modules:

```sh
Dev/Arm64/build-application --finish "$PWD/BlackBox-candidate.app"
open "$PWD/BlackBox-candidate.app"
```

### Original editor compiler commands

Upgrade the prepared application image, or extract the updated editor
candidate and finish its application bundle:

```sh
Check/DarwinArm64/run-native-editor-compiler "$PWD/text-interaction-image"
Dev/Arm64/build-application --finish "$PWD/BlackBox-editor-candidate.app"
open "$PWD/BlackBox-editor-candidate.app"
```

In a focused BlackBox text view enter an unsaved module, for example:

```
MODULE DevEditorDemo;
IMPORT Log;
PROCEDURE Run*;
BEGIN Log.String("Editor compilation OK"); Log.Ln END Run;
END DevEditorDemo.
```

Execute the normal DevCompiler.Compile command (original Dev menu);
then execute DevEditorDemo.Run. Edit the text without saving, compile
again, and check that the OCF and OSF were recreated in the workspace.
For a loaded module use DevCompiler.CompileAndUnload; existing reference
counts must still prevent unsafe unloading. Select a complete module in
a larger document and invoke DevCompiler.CompileSelection. Introduce an
undeclared identifier and retry; the graphical log should report the
diagnostic number and document position, and the caret should move to
that position. Correct it and compile again. Open an ODC source document
and repeat without saving the ODC. Confirm the original ODC is unchanged.
The QEMU witness does not substitute for a real graphical focus/caret test.

### Plain-text source conversion

The updated candidate includes original StdTextConv and the .cp file-type
association in StdConfig. Extract and finalize it:

```sh
tar xzf Check/bbcp-arm64-textconv-candidate.tar.gz
Dev/Arm64/build-application --finish "$PWD/BlackBox-textconv-candidate.app"
open "$PWD/BlackBox-textconv-candidate.app"
```

Open the supplied HelloArm64.cp from the current versioned workspace (or
a CP file with Hungarian characters in a comment). Check that it opens
as an editable text view, then execute DevCompiler.Compile and
DevHelloArm64.Run. Edit without saving, compile, and Save As a new .cp
file. Confirm UTF-8 without BOM and LF line separators. Also test
.txt Windows text, .utf8 with BOM, .utf UTF-16, and .dat hex import.
The original UTF-8 converter maps supplementary characters to '?' and
malformed UTF-8 falls back to Windows text. Native QEMU verified the
actual converter lookup, import, compile, load and byte-exact export;
the GUI file chooser and save dialog require physical testing.

### Compiler diagnostic markers

```sh
tar xzf Check/bbcp-arm64-markers-candidate.tar.gz
Dev/Arm64/build-application --finish "$PWD/BlackBox-markers-candidate.app"
open "$PWD/BlackBox-markers-candidate.app"
```

In a focused source document introduce two undeclared identifiers on
separate lines and invoke DevCompiler.Compile. Verify embedded graphical
markers, the first diagnostic status from Dev/Rsrc/Errors.odc and caret
navigation. Click a marker, toggle its message with a double-click,
and invoke DevMarkers.NextError. Correct the source and recompile:
obsolete markers should disappear without deleting other embedded views.
Repeat with DevCompiler.CompileSelection, including a stale marker before
the selected range. Verify markers are not persisted when saving the ODC.
For the prepared native image regression:

```sh
Check/DarwinArm64/run-native-markers "$PWD/textconv-production-image"
```

### Native module lists and subsystem builds

```sh
tar xzf Check/bbcp-arm64-modulelist-candidate.tar.gz
Dev/Arm64/build-application --finish "$PWD/BlackBox-modulelist-candidate.app"
open "$PWD/BlackBox-modulelist-candidate.app"
```

Create normal CP or ODC module sources under a writable subsystem's Mod
directory. Select two module names in dependency order and invoke
DevCompiler.CompileModuleList. Check that a later module sees the first
module's newly generated symbol file. Introduce a diagnostic in the
second source and verify the selected list stops and the source opens
at the first error. With DevCompiler.InitLogMarks, verify the diagnostic
instead appears in the log with its filename, line, column and description.

Use a commander View with DevCompiler.CompileThis followed by module
names, then one with DevCompiler.MakeList and an explicit subsystem name.
Check the generated auxiliary view lists dependencies before clients.
DevCompiler.CompileSubs should compile that subsystem in the same order.
Wildcard and variant selectors and non-default compile flags are not yet
supported. Verify actual mouse tracking of the commander View.

Prepared native image regression:

```sh
Check/DarwinArm64/run-native-modulelist "$PWD/markers-image"
```

### Compiler options, source selectors and filename variants

```sh
tar xzf Check/bbcp-arm64-options-candidate.tar.gz
Dev/Arm64/build-application --finish "$PWD/BlackBox-options-candidate.app"
open "$PWD/BlackBox-options-candidate.app"
```

In a focused source view invoke DevCompiler.CompileOpt with "" and "!".
Verify a nonconstant ASSERT expression is executed by default, omitted
only when explicitly requested, and restored by the next default compile.
An ordinary IF and HALT must not disappear. With "----", verify the OSF is
generated without creating a new OCF; any previous OCF is left alone.
With "$", verify the original Oberon mode rejects Component Pascal
specific record attributes. Try an unsupported partial "-" or "!!" and
confirm no compilation occurs.

Create an ODC source with original DevSelectors left/middle/right views,
then use a list entry such as DevExample ("Mode": "On"). Check the
selected variant compiles; click the selectors to toggle and expand.
Create an explicit subsystem with normal and __arm64 / __amd64 sources.
Use DevCompiler.MakeList or CompileSubs with e.g. Example @arm64, and
verify the selected source file appears in logical dependency order.
Test + and * for their non-base and all-subsystem scopes respectively;
use an isolated fixture workspace rather than attempting to build the
entire remaining unported repository in one command.

Prepared native image regression (includes two backend relinks):

```sh
Check/DarwinArm64/run-native-options "$PWD/modulelist-image"
```

### ARM64 OCF source and procedure references

Run the prepared-image regression on Apple Silicon (use a disposable
copy of the previous prepared options image):

```sh
Check/DarwinArm64/run-native-options "$PWD/options-image"
```

The NativeDebugRefs witness compiles and dynamically loads an ARM64
module, uses the original Kernel reference reader to verify procedure
ranges, and checks the exact source offset of a generated HALT instruction
without executing the trap. Full interactive trap inspection and local
variable display are not covered by this stage.

### ARM64 hardware trap backtraces

Run this batch with the record-field debug changes. The runner
uses the Apple command-line tools and libffi to build the Darwin kernel dylib.
It rebuilds the Kernel, platform hooks, StdLoader and native compiler in a
disposable copy. The two archives supply the runtime sources and the
editor-capable bootstrap compiler.
The build needs Python 3 and `pkg-config`.
If libffi is installed through Homebrew and `pkg-config --exists libffi` fails,
set `PKG_CONFIG_PATH` to include `$(brew --prefix libffi)/lib/pkgconfig`.

Run the following Bash block from a logged-in desktop session to see the
real GTK2/Quartz trap window. Use `--std-debug` in place of
`--std-debug-window` for the text-model checks from a terminal without GTK.

```bash
(
  set -e
  set -o pipefail
  test "$(uname -m)" = arm64
  test "$(uname -s)" = Darwin
  trap_test_dir=$(mktemp -d "$PWD/apple-silicon-traps.XXXXXX")
  tar xzf Check/bbcp-arm64-native-system-image.tar.gz -C "$trap_test_dir"
  tar xzf Check/bbcp-arm64-debug-refs-candidate.tar.gz -C "$trap_test_dir"
  printf 'Test directory: %s\n' "$trap_test_dir"
  {
    sw_vers
    Check/DarwinArm64/run-native-language --require-trap-stack \
      --rebuild-trap-runtime "$trap_test_dir/image/Kernel.cp" \
      --rebuild-debug-loader "$trap_test_dir/image/Loader.cp" \
      --rebuild-debug-compiler \
      --std-debug-window "$trap_test_dir/BlackBox-debug-refs-candidate.app"
  } 2>&1 | tee "$trap_test_dir/native-trap-stack.log"
)
```

- [ ] The native compiler rebuilds and relinks twice. The language batch prints
  `Debug locals: scalar and address reference forms, live FP offsets and nested scopes OK`.
  It uses the original Kernel reference reader to check the OCF records
  against live parameter and local addresses, including ANYPTR, SYSTEM.PTR,
  an untagged record pointer and a procedure variable.
- [ ] `NativePackedDebugRefs.Fault` reports its intentional `HALT(77)` and
  the log prints
  `Tagged debug locals: packed descriptor fixups and captured pointer values OK`.
  The test checks an unaligned descriptor slot against the allocated record's
  type and verifies nil, direct and forwarded pointer values.
- [ ] `NativeTrapArrays.Fault` reports its intentional `HALT(77)` and the log
  prints `Trap arrays: fixed locals, value and VAR parameters, and unavailable external storage OK`.
  The test checks a bounded prefix for Boolean and INTEGER arrays, including
  the caller's updated VAR array, and rejects values outside the stack snapshot.
- [ ] `NativeTrapRecords.Fault` reports its intentional `HALT(77)` and the log
  prints `Trap records: inherited scalar fields, value and VAR parameters, and unavailable external storage OK`.
  The test checks inherited scalar fields, the declared base-only view of a
  derived VAR record, the preview limit, and unavailable external fields.
- [ ] The intentional `HALT(77)` reports `NativeTrapStack.Leaf` at source
  offset 362, `NativeTrapStack.Middle` at 407, and `NativeTrapStack.Entry`
  at 469, in that order. PC and FP addresses vary by run. The report header
  can show zero SP and FP because its frame rows come from the snapshot.
- [ ] The command recovers, the log prints
  `Trap stack: three frames and exact source offsets OK`, and the runner
  reports `Trap viewer: captured frames available during reporting and cleared after recovery`.
  The viewer resolves the three frames using the Kernel API and checks that
  captured data is unavailable before the trap and after recovery.
- [ ] Two additional `HALT(77)` tests identify the nested leaf and its
  method as `NativeTrapViewerFrames.Left.Step.Leaf` and
  `NativeTrapViewerFrames.Left.Step` on the first stack, then
  `NativeTrapViewerFrames.Right.Step.Leaf` and
  `NativeTrapViewerFrames.Right.Step` on the second stack. Both traps
  recover and the log prints
  `Trap viewer: receiver and lexical procedure names distinguish both stacks`.
- [ ] The text-model check prints
  `StdDebug: deferred trap view, captured frame text and recovery after failed open OK`.
  Its intentional `HALT(88)` in the window-open hook appears in the
  terminal log.
- [ ] The text-model check also prints
  `StdDebug: saved scalar and address values displayed`.
- [ ] The GTK trap window displays `TRAP 77` and the
  `NativeStdDebugProbe.Leaf`, `Middle` and `Entry` frames at offsets 824,
  929 and 1096. In Leaf, check `input = -123456`, `flag = TRUE`, `ratio = 1.25`,
  `small = -21`, `tag = U+03A9`, `wide = 4294967298`, `indirect = -9871`
  and `external = <unavailable>`. In Middle and Entry, check `caller = -9871`.
  Leaf changed Entry's local through a forwarded `VAR` parameter. Check
  `action = NIL`, equal nonzero hexadecimal addresses for `anything` and
  `payload`, and `raw = 123456789ABCH` in Leaf. The raw pointer value is
  also written through a forwarded `VAR` parameter.
  Check `preview = [3, -4, 5, 0, 0, 0, 0, 0, ...]`, showing eight of the
  array's ten elements, and `sample = {count = 18, ready = TRUE}`, showing
  an inherited field and a field declared on the derived record.
  Verify that the window fits on screen. Close the window
  and confirm that the terminal prints
  `StdDebug: trap window closed`.
- [ ] The runner exits zero with `Native ARM64 language regression suite passed`.
- [ ] Keep `native-trap-stack.log` on failure, including the first build,
  dyld, signing, or backtrace error. The strict runner fails if the snapshot
  is unavailable, the frames or offsets differ, or recovery fails.

The previous Apple Silicon batches passed, including fixed-array previews,
tagged-pointer values, both qualified stacks, and the Quartz trap window.
Physical verification of record previews is pending. The trap window shows
values copied before hardware-trap recovery. The copied bytes are bounded
per frame and per trap. An indirect `VAR` parameter displays its value when
its entire target was captured in the same frame or a caller's frame. Global
and heap targets display as unavailable.

### Current alpha bundle (single reproducible build)

```sh
Dev/Arm64/build-release --smoke "$PWD/BlackBox-alpha.app"
```

Unpacks the pristine text-interaction seed, runs `run-native-windows`,
`build-application` (runtime/loader/trap-stack rebuild, GTK modules, editor
compiler, textconv, packaging), stamps `Resources/BlackBox/BUILD-INFO`,
re-signs, audits the bundle and launches it with a clean HOME and no
`BBCP_*` variables. Requires an arm64 GTK2/Quartz stack and libffi.

Pending physical checks (Finder double-click): workspace/log/menus open;
open, edit, save, reopen an .odc; compile an unsaved selection and run the
module; compiler diagnostic; intentional trap and recovery; quit and relaunch
with Application Support state intact; clipboard and drag-and-drop.
Hardened Runtime/notarization of the generated-code path is untested.

### Hardened Runtime witness (ad-hoc, not notarization)

```sh
Check/DarwinArm64/run-hardened-runtime "$PWD/BlackBox-alpha.app" --gui
```

Works on a disposable copy re-signed with `--options runtime` and
`Dev/Arm64/hardened-runtime.entitlements`. Verified on Apple Silicon:
- without `disable-library-validation`, dyld refuses the bundle's own
  ad-hoc `libbbcp-kernel.dylib` (negative control);
- OCF loading (anonymous mmap RW, then mprotect RX), compile-and-run and the
  trap path need neither JIT nor unsigned-executable-memory entitlements;
- GTK callbacks go through libffi closures; a regularly signed libffi (or
  Apple's) is killed with `Code Signature Invalid` unless
  `allow-unsigned-executable-memory` is granted (`allow-jit` does not help).
  The Homebrew libffi passes without it only because it is linker-signed.

### Self-contained GTK bundle

```sh
Dev/Arm64/build-release --smoke --bundle-gtk "$PWD/BlackBox-alpha.app"
Check/DarwinArm64/run-bundled-app "$PWD/BlackBox-alpha.app"
```

Verified: 35 dylibs in Contents/Frameworks, no `/opt/homebrew` or
`/usr/local` reference in any binary, every binary signed with the runtime
flag, compile-and-run with an empty environment, clean-HOME GUI launch (shell
and `open`) mapping only bundled dylibs; also with an Apple Development
identity (one Team ID, no library-validation entitlement).
Pending: Developer ID + notarization + stapling, quarantined download under
Gatekeeper, a Mac without Homebrew, input-method (im-quartz) and printing
use, and the Finder edit/compile/trap checklist on the bundled app.

The bundled build runs `run-native-textconv` before packaging. The check
exports to an existing writable .cp file with `Files.ask`, checks the new
bytes, then restores the original with `Files.dontAsk` for a byte-for-byte
comparison. Expect `Writable document replacement with Files.ask and
Files.dontAsk OK`, followed by the reflective import, compilation, export
and GC success message. Apple Silicon verification of this updated check
is pending. `Check/DarwinArm64/run-platform` also verifies that `Files.ask`
preserves a read-only destination.

### SET membership with out-of-range elements

`x IN s` is FALSE (not a trap) when x is outside 0..31; INCL/EXCL still trap.
The ARM64 backend wrongly applied the INCL range check to IN, which made every
mouse click in a text view (after the first focusing click) trap with 134 in
`TextControllers.PrepareToTrack` (`mode = none = -1`). `NativeSetIn` is part of
`run-native-language`. Every OCF compiled by an earlier backend still contains
the trap, so the application must be rebuilt with all framework modules
recompiled by the fixed compiler. Physical check: new document, paste, select
all, click the Dev menu, click inside the document: no trap.

Regression and release flow for this fix:

```sh
Dev/Arm64/build-release --smoke --bundle-gtk "$PWD/BlackBox-alpha2.app"
Check/DarwinArm64/run-bundled-app "$PWD/BlackBox-alpha2.app"
Check/DarwinArm64/run-native-text-click "$PWD/BlackBox-alpha2.app"
```

`build-release` now runs `Dev/Arm64/recompile-image` after `build-application`:
all production modules are recompiled with the final compiler, in dependency
order, relinked, and repeated until every OSF and OCF (compile-time stamp
masked) reproduces; the app is then repackaged. `run-native-text-click` drives
the real GTK startup (New, Paste, Select All, mouse track) and fails on any
trap; it fails on builds made before the `IN` fix.

### Menu commands, control frames and the original framework modules

The alpha menus failed because the image carried only a subset of the original
framework: `StdStdCFrames` (the control-frame directory behind every dialog
control) was never built, so Help > About and Edit > Preferences dereferenced
`StdCFrames.dir = NIL`; `TextCmds`, `DevDebug`, `DevCmds`, the Obx examples and
others were absent; the top-level `Docu/` documents were not packaged; and the
Windows-only `Mdi` menu was shipped. Fixed by:

- `Dev/Arm64/port-original-modules.py IMAGE [Module ...]` exports the original
  ODC modules the image lacks (Dev, Std, System, Text, Form, Obx, Xhtml) and
  compiles them in dependency order. `build-release` runs it after
  `build-application`; `run-native-lin-gtk --init` runs it for `StdStdCFrames`
  (and `Controls`) before `LinInit`, which again imports `StdStdCFrames` as in
  the original. The only remaining gap listed in `PENDING` is DevHeapSpy (it
  keeps heap pointers in 4-byte `SYSTEM.VAL` conversions, valid only below
  4 GB). DevBrowser and DevAnalyzer use the prepared frontend (`InitText`,
  `Diagnostic`) through two small adaptations.
- Backend: string concatenation `a + b + ...` in assignments, `x$` views passed
  to fixed-array value/IN and open-array formals, floating-point MIN/MAX, and
  larger code buffers (modules like StdStdCFrames have 8000 lines), and frames
  up to 256 KB (was 32 KB; FigModels has a 40000 byte local) whose pages are
  touched in order so the stack guard is still hit.
  `NativeStringJoin` (in `run-native-language`) checks results and 202 traps.
- Packaging copies only the Linux distribution subsystems that have ported
  code (Comm, Dev, Docu, Fig, Form, Lin, Obx, Paket, Std, System, Text, Xhtml)
  and the top-level `Docu/` documents. `Mdi`, `Win`, `Ole`, `Ctl`, `Com`, BSD,
  `Sql` and `Cons` are left out.
- `Controls` computes `-c.min` for a default INTEGER up-down field; the export
  keeps the original (wrapped) result instead of trapping. `DevDebug` no longer
  replaces the ARM64 `StdDebug` trap viewer.

Checks (macOS arm64, display required for the second):

```sh
python3 -I Check/DarwinArm64/check-menu-commands.py /path/BlackBox.app
Check/DarwinArm64/run-native-menu-commands /path/BlackBox.app
Check/DarwinArm64/run-native-language --require-trap-stack /path/BlackBox.app
```

`check-menu-commands.py` also runs inside `build-release`: every module named by
an installed `Rsrc/Menus.odc` must have an OCF. Pending physical checks: click
through every menu item; Edit > Preferences controls, Text > Find/Replace
dialog interaction, Obx examples, Dev > Loaded Modules view, the Client Interface browser output,
the DevAnalyzer marker results and the Fig menu (only compiled and opened by
`run-native-menu-commands`, not exercised).

### Comm and Paket

`Comm` (CommStreams, CommTCP, CommV24, the Obx stream examples) and `Paket`
(HTTP package feed) are ported from the original ODCs. The portable modules are
compiled unchanged; the platform drivers `CommTCP__Lin` and `CommV24__Lin` are
read from the original Linux ODCs and adapted by `VARIANTS` in
`Dev/Arm64/port-original-modules.py` (regular-expression edits with expected
match counts) onto Darwin bindings:

- `Darwin/Mod/NetLib.cp` (`DarwinNetLib`, libSystem sockets with Darwin
  constants and LP64 layouts: `sin_len`, `addrinfo` with `ai_canonname` before
  `ai_addr`, 16-byte `timeval`, `fd_set` of 32 words), `NetExt.cp`
  (`DarwinNetExt`: sockets get `SO_NOSIGPIPE` because Darwin has no
  `MSG_NOSIGNAL`; `htons`, `sockaddr_in` initialisation),
  `NetIoctl.cp` (`ioctl` is variadic and its argument goes on the stack on Apple
  ARM64, so `foreign.c` exports `bbcp_net_ioctl`; this needs the rebuilt
  `libbbcp-kernel.dylib`) and `SerialLib.cp` (Darwin `termios`, 72 bytes with
  8-byte flags; `open` declared with its two fixed arguments).
- Backend: `VAR [nil]` references to fixed untagged scalar arrays (`fd_set`
  for `select`) use the C address-only ABI, like untagged records.
- Ports above 32767 no longer pass through a checked `SHORT`
  (`htons(INTEGER)`); Darwin's ephemeral ports start at 49152.
- Without `Dialog.platform = linux` (the headless starters) `CommTCP` does not
  load its driver; the tests call `Kernel.LoadMod("CommTCP__Lin")`.

```sh
Check/DarwinArm64/run-native-comm /path/BlackBox.app
```

(also accepts a prepared image directory; no display or network is needed).
`NativeCommTCP` does a loopback listener/accept/connect with 5000 and 30000 byte
transfers (partial writes), `IsConnected` after the peer closes, `127.0.0.1` and
`localhost`, address in use, malformed local/remote addresses, an unresolvable
name, an unknown protocol and a refused connection. `NativeCommV24` opens a
pseudo-terminal slave as a 9600 baud port, exchanges bytes in both directions,
checks `Available`, `SetBreak`, `Close` and a missing device.

Paket download:

```sh
Check/DarwinArm64/run-native-paket-http /path/BlackBox.app
```

starts the real LinInit, runs an in-process `CommTCP` HTTP server on a loopback
port and downloads through a test copy of the original `PaketHttp` (made by
`export-paket-test.py`; the only change is a `testPort` variable replacing the
literal `:80`; the copy is never installed). It checks a 300000 byte
`Content-Length` body, a chunked body in 500 byte chunks and a 404 that produces
no file. The real port 80 is not used (it needs privileges and exposes a local
service), so the Paket controller window and the menu clicks stay unverified.

Not verified: HTTPS (no TLS module exists), real serial hardware, modem-line
control (`SetDTR`/`SetRTS`/`CTSState` compile; a pty has no modem lines), IPv6
(the original driver is IPv4 only) and the Paket menu clicks.

### Sql

The original `Sql` subsystem (SqlDrivers, SqlDB, SqlControls, SqlBrowser and the
Obx examples) is compiled unchanged. Two Darwin drivers implement the original
`SqlDrivers` interface (`Open(id, password, datasource, ...)`):

- `SqlSqlite` (protocol `"SqlSqlite"`, datasource a file name or `:memory:`) on
  the system `libsqlite3` (`DarwinSqliteLib`, alias `sqlite3`, override
  `BBCP_SQLITE_LIBRARY`). One transaction is always open; `Commit` ends it and
  begins the next.
- `SqlOdbc` (protocol `"SqlOdbc"`, as in the original documentation and
  `SqlObxDB`) on an ODBC 3 driver manager (`DarwinOdbcLib`, alias `iodbc`, default
  `libiodbc.2.dylib` which macOS provides, then unixODBC's `libodbc.2.dylib`;
  override `BBCP_ODBC_LIBRARY`). Auto-commit is off; blobs go through
  `SQLBindParameter`; every column is read with `SQLGetData` in chunks, so long
  values are not truncated.
- `SqlMemTable` is the in-memory result table both drivers share.
- Backend: `SYSTEM.THISARRAY(adr, len)` is accepted as the actual for a tagged
  open-array `VAR`/`OUT` formal (needed by `SqlDB.ReadItem`).

```sh
Check/DarwinArm64/run-native-sql /path/BlackBox.app
```

`NativeSqlSqlite` runs the original `SqlDB` (embedded variables, `Row`, dates,
currency, blobs up to 300 bytes, names/types, rollback/commit, errors, bad
protocol/file). `NativeSqlOdbc` runs against the system driver manager and
`odbc-fixture.c`, a small ODBC driver built by the runner (DSN `BBCPFixture`
through `ODBCINI`; fixed result sets for column types, NULLs, a 20000 character
value, blobs, transaction counters and errors). It tests the manager and the
BBCP driver, not any database product. Not verified: a real database ODBC
driver, the original `SqlObxDB` example (it expects a text-file data source
"Test Database"), asynchronous execution, and the Sql menu windows on screen.

### O7 ARMv6M compatibility: optional integer arithmetic checks

The unmodified O7 BlackBox 2 compiler uses `SHORT(SHORT(x))` to serialize
bytes and 32-bit modular arithmetic to construct instruction words/checksums.
Before this fix `O7ARMv6MP.Compile MicroCRC16CCITT1021/s` traps 134 in
`O7Files.WriteNum`; a minimal module traps 138 in `O7ARMv6MG.Put2orig`.
The original AMD64 editor enables arithmetic overflow/narrowing checks only
with `+`. Restore that editor behavior while keeping checked CLI `compile`
and explicit `+`, array bounds, pointer, allocation and other checks intact.
The headless test uses `CompileOCFOptions` with `editorOptions`.

On Apple Silicon, rebuild the alpha from the patched source (old OCFs retain
old instructions; merely replacing a launcher does not fix them):

```sh
Dev/Arm64/build-release --smoke --bundle-gtk "$PWD/BlackBox-o7.app"
Check/DarwinArm64/run-native-o7 "$PWD/BlackBox-o7.app" /absolute/path/O7.zip
```

The regression compiles the original O7Files2 and ARMv6M dependency chain,
feeds the exact Commander argument from Micro/Docu/Quick-Start.odc, compiles a
minimal second source, checks nonempty `.smb` and `.a6m` output, and checks
strict traps 134 and 138 as well as retained bounds trap 135 in compatibility
mode. QEMU verifies both independent mappings and byte-identical O7 outputs.
For the physical GUI test install the O7/Micro subsystems, unload or restart
BlackBox, recompile O7 using the BlackBox 2 commands from O7/Docu/Quick-Start
(no `+`), then execute `O7ARMv6MP.Compile MicroCRC16CCITT1021/s`. Expected:
normal return and both output files under Micro/Files. Physical macOS GUI
trap recovery, the entire Micro list and ARMv7M are not covered by this test.

### Both full O7 Micro Quick-Start lists and repeat builds

The full regression reads both ordered Commander lists directly from the
original O7.zip (38 ARMv6M and 51 ARMv7M modules in the tested archive).
It rebuilds both O7 compilers in editor-compatible arithmetic mode and
checks the generated .smb and .a6m/.a7m files, checksums, imported keys,
section lengths and byte reproducibility. The two targets share symbol
files. Run against a freshly built app after applying both O7 patches:

```sh
Dev/Arm64/build-release --smoke --bundle-gtk "$PWD/BlackBox-o7.app"
Check/DarwinArm64/run-native-o7 --full "$PWD/BlackBox-o7.app" /absolute/path/O7.zip
```

The runner uses private copies of the application resources; it does not
modify the installed O7 archive or files. It executes each list alone,
both orders in a shared directory, and repeats both lists without removing
the outputs, including again in a fresh process. Linux QEMU additionally
checks a second mapping. Before the Files.ask correction, a warm build
trapped in O7Files.Register because DarwinBootFiles refused ordinary
writable replacements. The platform test checks writable replacement,
read-only and symlink refusal, and publication at a new destination.

For GUI confirmation on physical Apple Silicon: install the original O7
and Micro subsystems into the rebuilt application, compile the O7 modules
using their BlackBox 2 instructions (without +), execute both full
commands from Micro/Docu/Quick-Start.odc, then repeat both without deleting
the output files. Expected: no traps, no compilation errors, and both
architectures' object files retained. This verifies host cross-compilation;
the resulting Cortex-M programs still need separate target execution tests.

### Application trap recovery (including the original O7 failure)

Two independent startup defects were reproduced under QEMU: the old
DarwinPlatform.Start ran the loop without a recovery scope (SIGTRAP,
exit 133 on HALT), and LinInit skipped StdDebug when DevDebug was present.
Since the ARM64 DevDebug export intentionally does not install its legacy
viewer, Kernel.HandleTrap called FatalError (exit 1) even inside Kernel.Try.
The corrected runtime uses a protected restart loop, registers linked CP
code ranges and always loads StdDebug.

Rebuild a new release, not just its dylib. On Apple Silicon:

```sh
Dev/Arm64/build-release --smoke --bundle-gtk "$PWD/BlackBox-traps.app"
Check/DarwinArm64/run-native-loop-trap "$PWD/BlackBox-traps.app"
Check/DarwinArm64/run-native-o7 --expect-trap "$PWD/BlackBox-traps.app" /absolute/path/O7.zip
```

The smoke build already runs the first regression. That test includes
HALT(77), a trap in the statically linked Kernel, nested Kernel.Try,
Services.Try narrowing trap 134, a hardware memory-read fault 203,
trap cleanup, continued scheduled actions, and StdDebug recovery with
the real DevDebug loaded. A headless view hook validates the trap text,
source positions, deferred opening and recovery after an opening fault.
The O7 regression deliberately **strictly** compiles the original O7
compiler in a private copy and reproduces the exact CRC Commander
argument; expected trap 134 in O7Files.WriteNum, recovered by Services.Try.
Normal O7 compilation still uses editor-compatible arithmetic.

Physical GUI verification: in the rebuilt app create a module containing
a parameterless exported procedure with HALT(77), compile it, and invoke
the command via a Commander. The trap window should open with the
procedure and source offset; the app must remain usable. Close the trap
window, invoke it again, and then invoke a normal command. This step
checks real GTK2/Quartz event dispatch and window rendering, not covered
by the QEMU headless view hook.

### ARM64 compiler Log format and alternate source filenames

Rebuild the application from the patched sources. Open
`O7/Mod/Files2.odc`, whose declaration is `MODULE O7Files;`, and compile it
with Ctrl+K (or use `DevCompiler.CompileThis O7Files2`). The Log should
display `compiling "O7Files"   <code bytes>   <global data bytes>`.
The sizes are ARM64 OCF sizes, not the AMD64 sizes. Outputs must be
`O7/Code/Files.ocf` and `O7/Sym/Files.osf`, not Files2.ocf/osf.

Use the existing options and subsystem-list regression on a disposable
prepared image (the options runner relinks the compiler):

```sh
Check/DarwinArm64/run-native-options "$PWD/options-image"
Check/DarwinArm64/run-native-o7 --alias "$PWD/BlackBox.app" /path/to/O7.zip
```

The latter isolates the unmodified Files2.odc in a private copy and
generates the compile list from its declared name. It must emit the
O7Files log line and canonical object filename. The module-list witness
compares logged code/data bytes with the OCF header, tests symbol-only
compilation after a normal compilation, and exercises both a lone
alternate filename and a canonical/alternate pair. With both sources
present, the automatic list builds alternates before the canonical
provider and importers; explicit compile lists can choose either file.

### WAF compiler limits

Rebuild the ARM64 compiler and application with the updated Dev/Arm64
sources. In an initialized, disposable BlackBox workspace, copy
`Check/DarwinArm64/NativeWafCompilerLimits.cp` to the workspace root.
Run (using the rebuilt native command executable):

    /path/to/bbcp-command.macho compile-compat NativeWafCompilerLimits.cp
    /path/to/bbcp-command.macho NativeWafCompilerLimits Run

Expected: `WAF compiler limits: large frame, GC and covariant IN array OK`.
The witness exercises three 65536-element local arrays (over 256 KiB),
nested access, zero initialization, two typed pointer arrays passed to
IN ARRAY OF ANYPTR, and live local pointers across Kernel.Collect.
