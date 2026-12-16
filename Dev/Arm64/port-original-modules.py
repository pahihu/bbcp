#!/usr/bin/env python3
"""Export and compile the original framework modules that the application
needs but that no earlier porting stage prepared (control frames, text and
developer commands, debugger, Obx examples, ...).

Every module is read from its original ODC in the Linux distribution
(Dev Std System Text Form Fig Obx Xhtml; Mod64 overrides Mod as in the AMD64
build). Embedded-view markers are dropped; the ODC files are never changed.
ADAPT lists the few textual substitutions that are still needed, each of
which must match exactly once. Modules that already have an OCF in the image
are left alone, so earlier adapted exports keep precedence.

Usage:
    port-original-modules.py IMAGE [Module ...]   export and compile
    port-original-modules.py IMAGE --list         show what would be done
Without module names every missing module is attempted, in dependency order
(repeated passes until no further module compiles). Anything that fails and
is not named in PENDING is an error. macOS/arm64: compiles with the image's
own bbcp-command.macho.
"""
import re
import shutil
import subprocess
import sys
from pathlib import Path
from runpy import run_path

repo = Path(__file__).resolve().parents[2]
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]

SUBSYSTEMS = ["Dev", "Std", "System", "Text", "Form", "Fig", "Obx", "Xhtml", "Comm", "Paket", "Sql"]

# Platform-specific or toolchain modules that have no meaning for the ARM64
# application (x86/AMD64 code generators, PE/ELF linkers, 32-bit variants).
EXCLUDE_PATTERNS = [r"DevCP.*", r"DevCompiler64", r"DevLnk.*", r"DevLinker.*",
                    r"DevBootLinker", r"SMath",
                    r"Kernel64", r"Files64", r"Stores64"]

# Compile or runtime gaps that are known and documented; they are reported
# but are not errors. See Check/bbcp-apple-silicon-tests.md.
PENDING = {
    "DevHeapSpy": "keeps heap pointers in 4-byte SYSTEM.VAL conversions (assumes addresses below 4 GB)",
}

# module -> list of (old, new); each old string must occur exactly once.
ADAPT = {
    # Same text as export-dev-commanders.py (the two compile paths must agree).
    "Controls": [
        ("\t\t\tm := -c.min;\n",
         "\t\t\tIF c.min = MIN(INTEGER) THEN m := MIN(INTEGER) ELSE m := -c.min END;\n"),
    ],
    "DevAnalyzer": [
        # The prepared frontend reads a character array (InitText) and reports
        # diagnostics through DevCPM.Diagnostic, as the native DevCompiler does.
        ("\t\tsourceR: TextModels.Reader;", "\t\tsourceR: TextModels.Reader; sourceFirst: INTEGER;"),
        ("\t\tCPM.Init(source, log);\n", "\t\tReadSource(source);\n"),
        ("CPM.InsertMarks(source.Base());", "InsertDiagnostics(source.Base());"),
        ("\tPROCEDURE ProcessModule (",
         "\tPROCEDURE ReadSource (r: TextModels.Reader);\n"
         "\t\tVAR a: POINTER TO ARRAY OF CHAR; n, i: INTEGER;\n"
         "\tBEGIN\n"
         "\t\tsourceFirst := r.Pos(); n := r.Base().Length() - sourceFirst;\n"
         "\t\tNEW(a, n + 1);\n"
         "\t\tFOR i := 0 TO n - 1 DO\n"
         "\t\t\tr.Read;\n"
         "\t\t\tIF r.view # NIL THEN a[i] := \" \" ELSE a[i] := r.char END\n"
         "\t\tEND;\n"
         "\t\ta[n] := 0X; CPM.InitText(a^, n)\n"
         "\tEND ReadSource;\n\n"
         "\tPROCEDURE InsertDiagnostics (t: TextModels.Model);\n"
         "\t\tVAR i, j, number, offset: INTEGER; offsets: ARRAY 64 OF INTEGER;\n"
         "\tBEGIN\n"
         "\t\ti := 0;\n"
         "\t\tWHILE (i < LEN(offsets)) & CPM.Diagnostic(i, number, offset) DO\n"
         "\t\t\toffset := sourceFirst + offset; offsets[i] := offset;\n"
         "\t\t\tFOR j := 0 TO i - 1 DO IF offsets[j] <= offsets[i] THEN INC(offset) END END;\n"
         "\t\t\tDevMarkers.Insert(t, offset, DevMarkers.dir.New(number)); INC(i)\n"
         "\t\tEND\n"
         "\tEND InsertDiagnostics;\n\n"
         "\tPROCEDURE ProcessModule ("),
    ],
    "DevBrowser": [
        # The prepared headless frontend has no TextModels reader interface;
        # the browser only needs an initialized, empty frontend to import
        # symbol files.
        ("DevCPM.Init(null.NewReader(NIL), null);", 'DevCPM.InitText("", 0);'),
    ],
    "DevDebug": [
        # The ARM64 trap viewer is StdDebug (Kernel.GetTrapFrame). DevDebug's
        # stack walker assumes the 32-bit Kernel layout and faults while
        # reporting, so loading DevDebug must not replace the viewer.
        ("\tKernel.InstallTrapViewer(Trap);\n", "\t(* ARM64: StdDebug stays the trap viewer *)\n"),
        # LP64: a primitive-type code is stored in a pointer-sized field; the
        # original converts a 4-byte INTEGER with SYSTEM.VAL.
        ("SYSTEM.VAL(Kernel.Type, ORD(f))", "TypeCode(f)"),
        ("\tPROCEDURE ShowVar (",
         "\tPROCEDURE TypeCode (f: SHORTCHAR): Kernel.Type;\n"
         "\t\tVAR a: SYSTEM.ADDRESS; t: Kernel.Type;\n"
         "\tBEGIN\n\t\ta := ORD(f); SYSTEM.PUT(SYSTEM.ADR(t), a); RETURN t\n"
         "\tEND TypeCode;\n\n\tPROCEDURE ShowVar ("),
    ],
}


# Platform variants (X__Lin) that are ported by substituting the Darwin
# bindings for the Linux ones. Each entry: module -> (original ODC, edits);
# an edit is (regular expression, replacement, expected number of matches).
# The module keeps the original name: the portable front module loads it
# through Kernel.LoadMod("CommTCP__Lin") because Dialog.platform is linux.
VARIANTS = {
    "CommTCP__Lin": ("Comm/Mod/TCP__Lin.odc", [
        (r"SYSTEM, Libc := LinLibc, Net := LinNet, Ioctl := LinIoctl,",
         "SYSTEM, Net := DarwinNetLib, Ext := DarwinNetExt, Ioctl := DarwinNetIoctl,", 1),
        (r"Libc\.__errno_location\(\)", "Libc.__error()", 1),
        (r"\bLibc\.", "Net.", 0),
        (r"\bNet\.(socket|accept|htons)\(", r"Ext.\1(", 0),
        (r"Ext\.htons\(SHORT\((\w+)\)\)", r"Ext.htons(\1)", 3),     # ports above 32767 must not range-trap
        (r"adr\.sin_family := Net\.PF_INET;", "Ext.InitIn(adr);", 3),
        (r"SYSTEM\.VAL\(Net\.sockaddr, adr\)", "adr", 5),
        (r"MakeAdr\(SYSTEM\.VAL\(Net\.sockaddr_in, adr\), tcpstream\.remoteAdr\);",
         "Ext.StorageToIn(adr, inadr); MakeAdr(inadr, tcpstream.remoteAdr);", 1),
        (r"adr: Net\.sockaddr_storage;", "adr: Net.sockaddr_storage; inadr: Net.sockaddr_in;", 1),
        (r"Net\.getaddrinfo\(shortPName, NIL, hints, result\)",
         "Net.getaddrinfo(shortPName, 0, hints, result)", 1),
        (r"Ioctl\.ioctl1\(([^,]+), ([^,]+), ([^)]+)\)", r"Ioctl.Ioctl(\1, \2, SYSTEM.ADR(\3))", 3),
        (r"LinLibc symbol file and in the Linux documentation", "DarwinNetLib symbol file and in the macOS documentation", 1),
        (r"LinNet symbol file and in the Linux documentation", "DarwinNetLib symbol file and in the macOS documentation", 1),
    ]),
    "CommV24__Lin": ("Comm/Mod/V24__Lin.odc", [
        (r"SYSTEM, Libc := LinLibc, Termios := LinTermios, Ioctl := LinIoctl, CommV24;",
         "SYSTEM, Lib := DarwinSerialLib, Ioctl := DarwinNetIoctl, CommV24;", 1),
        (r"\b(Libc|Termios)\.", "Lib.", 0),
        (r"Lib\.open\(ss, flags, \{1,4\} \(\* 022 \*\)\)", "Lib.open(ss, flags)", 1),
        (r"Ioctl\.ioctl1\(([^,]+), ([^,]+), (\w+)\)", r"Ioctl.Ioctl(\1, \2, SYSTEM.ADR(\3))", 8),
        (r"Ioctl\.ioctl0\(([^,]+), ([^)]+)\)", r"Ioctl.Ioctl(\1, \2, 0)", 2),
    ]),
}


# Darwin sources compiled first (module Darwin<Name>), in dependency order.
NATIVE = ["NetIoctl", "NetLib", "NetExt", "SerialLib", "SqliteLib", "OdbcLib"]
# Darwin database drivers for the original SqlDrivers interface (compiled after it).
SQL_DRIVERS = ["SqlMemTable", "SqlSqlite", "SqlOdbc"]


def excluded(name):
    return any(re.fullmatch(p, name) for p in EXCLUDE_PATTERNS)


def candidates():
    """name -> (source text, imports), from the original ODC files."""
    found = {}
    for sub in SUBSYSTEMS:
        files = {}
        for kind in ("Mod", "Mod64"):
            d = repo / sub / kind
            if d.is_dir():
                for f in sorted(d.glob("*.odc")):
                    if "__" not in f.name:      # per-platform variants
                        files[f.name] = f
        for f in files.values():
            try:
                text = read(f).replace("￼", "")
            except Exception:
                continue                         # e.g. documents that are not modules
            m = re.search(r"^\s*MODULE\s+(\w+)\s*;", text, re.M)
            if not m or excluded(m.group(1)):
                continue
            imp = re.search(r"\bIMPORT\b(.*?);", text, re.S)
            deps = []
            if imp:
                body = re.sub(r"\(\*.*?\*\)", "", imp.group(1), flags=re.S)
                deps = [i.split(":=")[-1].strip() for i in body.split(",") if i.strip()]
            for old, new in ADAPT.get(m.group(1), []):
                if text.count(old) != 1:
                    sys.exit(f"{m.group(1)}: adaptation text not found exactly once: {old!r}")
                text = text.replace(old, new)
            found[m.group(1)] = (text, deps)
    for name, (odc, edits) in VARIANTS.items():
        text = read(repo / odc).replace("￼", "")
        for pat, new, count in edits:
            text, n = re.subn(pat, new, text)
            if n == 0 or (count and n != count):
                sys.exit(f"{name}: edit {pat!r} matched {n} times, expected {count or 'at least one'}")
        imp = re.search(r"\bIMPORT\b(.*?);", text, re.S)
        body = re.sub(r"\(\*.*?\*\)", "", imp.group(1), flags=re.S)
        deps = [i.split(":=")[-1].strip() for i in body.split(",") if i.strip()]
        found[name] = (text, deps)
    return found


def main():
    args = sys.argv[1:]
    if not args:
        sys.exit(__doc__)
    image = Path(args.pop(0)).resolve()
    listing = "--list" in args
    names = [a for a in args if not a.startswith("--")]
    macho = image / "bbcp-command.macho"

    def has(kind, suffix, module):
        # Subsystem directories can appear while compiling (Obx/Code, ...).
        for s in [d.name for d in image.iterdir() if d.is_dir()]:
            if module.startswith(s) and len(module) > len(s) and module[len(s)].isupper() \
                    and (image / s / kind / (module[len(s):] + suffix)).is_file():
                return True
        return (image / "System" / kind / (module + suffix)).is_file() and not any(
            module.startswith(s) and len(module) > len(s) and module[len(s)].isupper()
            for s in ("Dev", "Std", "Text", "Form", "Fig", "Lin", "Obx", "Xhtml"))

    allmods = candidates()
    for n in names:
        if n not in allmods:
            sys.exit(f"unknown or excluded original module: {n}")
    wanted = set(names)
    if names:       # also port the original modules they import that are still missing
        pending = list(names)
        while pending:
            for d in allmods[pending.pop()][1]:
                if d in allmods and d not in wanted and not has("Code", ".ocf", d):
                    wanted.add(d); pending.append(d)
    todo = {n: v for n, v in allmods.items()
            if (not names or n in wanted) and not has("Code", ".ocf", n)}
    print(f"{len(allmods)} original modules, {len(todo)} to port")
    if listing:
        for n in sorted(todo):
            print(" ", n, "(pending)" if n in PENDING else "")
        return
    # Darwin bindings that the platform variants (CommTCP__Lin, CommV24__Lin) import.
    for native in NATIVE:
        if not (image / "Darwin/Sym" / (native + ".osf")).is_file():
            shutil.copyfile(repo / "Darwin/Mod" / (native + ".cp"), image / (native + ".cp"))
            r = subprocess.run([str(macho), "compile", native + ".cp"], cwd=image,
                               capture_output=True, text=True)
            if r.returncode != 0:
                sys.exit(f"cannot compile Darwin/Mod/{native}.cp:\n{(r.stdout + r.stderr)[-600:]}")
    compiled, failed = [], {}
    progress = True
    while progress:
        progress = False
        for n in sorted(todo):
            if n in compiled or n in failed:
                continue
            text, deps = todo[n]
            if not all(has("Sym", ".osf", d) or d == "SYSTEM" for d in deps):
                continue
            src = image / f"{n}.cp"
            src.write_text(text, encoding="utf-8")
            r = subprocess.run([str(macho), "compile", src.name], cwd=image,
                               capture_output=True, text=True)
            out = (r.stdout + r.stderr).strip()
            if r.returncode == 0 and has("Sym", ".osf", n):
                compiled.append(n); progress = True
            else:
                failed[n] = out[-400:] or f"status {r.returncode}"
                src.unlink()
    if has("Sym", ".osf", "SqlDrivers") and not names or "SqlDrivers" in names:
        for d in SQL_DRIVERS:
            if has("Sym", ".osf", d):
                continue
            shutil.copyfile(repo / "Darwin/Mod" / (d + ".cp"), image / (d + ".cp"))
            r = subprocess.run([str(macho), "compile", d + ".cp"], cwd=image,
                               capture_output=True, text=True)
            if r.returncode != 0:
                sys.exit(f"cannot compile Darwin/Mod/{d}.cp:\n{(r.stdout + r.stderr)[-600:]}")
            compiled.append(d)
    blocked = [n for n in todo if n not in compiled and n not in failed]
    print(f"compiled {len(compiled)}: {' '.join(compiled)}")
    bad = False
    for n, why in sorted(failed.items()):
        known = n in PENDING
        print(f"  {'pending' if known else 'FAILED '} {n}: {PENDING.get(n, why.replace(chr(10), ' | '))}")
        bad |= not known
    for n in sorted(blocked):
        missing = [d for d in todo[n][1] if d != "SYSTEM" and not has("Sym", ".osf", d)]
        known = n in PENDING or all(d in PENDING or d in failed and d in PENDING for d in missing)
        print(f"  {'pending' if known else 'BLOCKED'} {n}: waits for {' '.join(missing)}")
        bad |= not known
    if bad:
        sys.exit("some original modules could not be ported (see above)")


main()
