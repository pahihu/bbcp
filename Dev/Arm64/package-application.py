#!/usr/bin/env python3
"""Stage a production ARM64 application from a prepared native image.
Run the --build-application compiler stage first; no test OCFs are copied.
Complete the native launcher and kernel dylib on macOS with build-application.
"""
import hashlib
import plistlib
import shutil
import subprocess
import sys
from pathlib import Path

repo = Path(__file__).resolve().parents[2]
image, app = map(lambda p: Path(p).resolve(), sys.argv[1:])
if app.suffix != ".app" or app.exists():
    raise SystemExit("Destination must be a new .app directory")
required = (
    "Lin/Code/Init.ocf Lin/Code/GuiStart.ocf Lin/Code/Config.ocf "
    "Lin/Code/Backends.ocf Lin/Code/Fonts.ocf Lin/Code/Ports.ocf "
    "Lin/Code/Clipboard.ocf Lin/Code/Printers.ocf Lin/Code/Dialog.ocf "
    "Std/Code/Config.ocf Std/Code/TextConv.ocf Std/Sym/TextConv.osf Std/Code/Menus.ocf Std/Code/Interpreter.ocf "
    "Std/Code/Log.ocf Std/Code/Debug.ocf System/Code/Kernel.ocf Std/Code/Loader.ocf "
    "Dev/Code/CPVarm64.ocf Dev/Code/GuiCompile.ocf Dev/Sym/GuiCompile.osf "
    "Dev/Code/Compiler.ocf Dev/Sym/Compiler.osf Dev/Code/Markers.ocf Dev/Sym/Markers.osf "
    "System/Code/Controls.ocf System/Sym/Controls.osf Dev/Code/Commanders.ocf Dev/Sym/Commanders.osf "
    "Dev/Code/Selectors.ocf Dev/Sym/Selectors.osf"
).split()
for name in required:
    if not (image / name).is_file():
        raise SystemExit(f"Missing production module or symbol: {name}")
for name in ("LinGuiStart.cp", "LinInit.cp", "LinFonts.cp", "LinPorts.cp"):
    if "headless" in (image / name).read_text().lower():
        raise SystemExit(f"Refusing headless fixture: {name}")
if "LinGui.Start" not in (image / "LinGuiStart.cp").read_text():
    raise SystemExit("Not a production GTK startup")
# Audit the actual signed direct Mach-O before copying it.
import tempfile
with tempfile.TemporaryDirectory() as audit:
    subprocess.run([sys.executable, str(repo / "Check/DarwinArm64/check-linked-macho.py"),
                    str(image / "bbcp-command.macho"), audit], check=True)
contents = app / "Contents"
macos = contents / "MacOS"
seed = contents / "Resources/BlackBox"
macos.mkdir(parents=True)
seed.mkdir(parents=True)
shutil.copy2(image / "bbcp-command.macho", macos)
(macos / "bbcp-command.macho").chmod(0o755)
for subsystem in sorted(image.iterdir()):
    if not subsystem.is_dir() or subsystem.name in {"Native", "Check"}:
        continue
    if subsystem.name in {"Mdi", "Win", "Ole", "Ctl", "Com", "Fbsd", "Nbsd", "Obsd", "Fig", "Sql", "Paket", "Comm", "Cons"}:
        continue
    for kind, suffix in (("Code", ".ocf"), ("Sym", ".osf")):
        for f in sorted((subsystem / kind).glob("*" + suffix)):
            dest = seed / subsystem.name / kind / f.name
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(f, dest)
# Preserve original ODC resources and documentation without replacing them
# with exported CP text. Do not copy host-specific compiled files.
# Only the subsystems of the Linux distribution (the platform whose GTK2
# frameworks this application shares). Mdi, Win, Ole, Ctl, Com and the BSD
# variants carry Windows-only menus and modules. Fig is omitted until FigModels
# fits the ARM64 backend's 30000 byte frame limit; Sql, Paket, Comm and Cons
# have menus or tools whose modules are not ported (database, package feed,
# serial communication, console): a menu without code only produces errors.
DISTRIBUTION = {"Darwin", "Dev", "Docu", "Form", "Lin", "Obx", "Std", "System", "Text", "Xhtml"}
# The documentation subsystem keeps its documents directly in Docu/.
for f in sorted((repo / "Docu").rglob("*")):
    if f.is_file() and f.suffix.lower() in {".odc", ".png", ".jpg", ".gif"}:
        dest = seed / "Docu" / f.relative_to(repo / "Docu")
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(f, dest)
for subsystem in sorted(repo.iterdir()):
    if not subsystem.is_dir() or subsystem.name not in DISTRIBUTION:
        continue
    for kind in ("Rsrc", "Docu", "Mod", "Mod64"):
        source = subsystem / kind
        if not source.is_dir():
            continue
        for f in sorted(source.rglob("*")):
            if f.is_file() and f.suffix.lower() in {".odc", ".png", ".jpg", ".gif", ".cp"}:
                dest = seed / subsystem.name / kind / f.relative_to(source)
                dest.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(f, dest)
shutil.copyfile(repo / "Dev/Arm64/Compiler.cp", seed / "Dev/Mod/CompilerArm64.cp")
# Give users a small source file for the in-application compile command.
(seed / "HelloArm64.cp").write_text(
    'MODULE DevHelloArm64; IMPORT Log; PROCEDURE Run*; BEGIN Log.String("Hello ARM64"); Log.Ln END Run; END DevHelloArm64.\n')
digest = hashlib.sha256()
for f in sorted(seed.rglob("*")):
    if f.is_file():
        digest.update(str(f.relative_to(seed)).encode() + b"\0")
        digest.update(hashlib.sha256(f.read_bytes()).digest())
digest.update(hashlib.sha256((macos / "bbcp-command.macho").read_bytes()).digest())
(seed / "image-id").write_text(digest.hexdigest())
with (contents / "Info.plist").open("wb") as f:
    plistlib.dump(dict(CFBundleExecutable="BlackBox", CFBundleIdentifier="org.blackbox.bbcp.arm64",
                        CFBundleName="BlackBox", CFBundlePackageType="APPL",
                        CFBundleVersion="1", CFBundleShortVersionString="2.0",
                        LSMinimumSystemVersion="11.0", NSHighResolutionCapable=True), f)
print(f"Staged {len(list(seed.rglob('*.ocf')))} OCFs, {len(list(seed.rglob('*.osf')))} OSFs and {len(list(seed.rglob('*.odc')))} ODCs")
