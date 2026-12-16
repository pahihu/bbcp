#!/usr/bin/env python3
"""Check that every module named by a menu command or guard has a compiled
module in the application seed (Contents/Resources/BlackBox or a workspace).

A menu entry whose module is absent fails at run time with "code file for X
not found", so this is the static half of the menu regression; it does not
resolve procedure names. Menus come from the original */Rsrc/Menus.odc files
actually present in the seed. Known gaps are listed in PENDING and reported.

Usage: check-menu-commands.py APP-or-seed-dir
"""
import re
import sys
from pathlib import Path
from runpy import run_path

repo = Path(__file__).resolve().parents[2]
read = run_path(str(repo / "Dev/Arm64/export-foundation.py"))["read"]

PENDING = {
    "DevAnalyzer": "needs the original DevCPM.Init(reader, log) frontend interface",
    "DevBrowser": "needs the original DevCPM.Init(reader, log) frontend interface",
    "FigCmds": "FigModels exceeds the 30000 byte local frame limit",
    "DevDebugCmds": "not part of the original distribution",
    "OleClient": "Windows OLE only",
}
arg = Path(sys.argv[1]) if len(sys.argv) == 2 else sys.exit(__doc__)
seed = arg / "Contents/Resources/BlackBox" if (arg / "Contents").is_dir() else arg
subsystems = [d.name for d in seed.iterdir() if d.is_dir()]

def has_code(module):
    for s in subsystems:
        if module.startswith(s) and len(module) > len(s) and module[len(s)].isupper() \
                and (seed / s / "Code" / f"{module[len(s):]}.ocf").is_file():
            return True
    return (seed / "System/Code" / f"{module}.ocf").is_file()

missing, seen = {}, set()
for menu in sorted(seed.glob("*/Rsrc/Menus.odc")):
    text = read(menu)
    for line in text.splitlines():
        for cell in re.findall(r'"((?:[^"\\]|\\.)*)"', line):
            code = re.sub(r"'[^']*'", "''", cell)
            for module, proc in re.findall(r"\b([A-Z][A-Za-z0-9]*)\.([A-Za-z][A-Za-z0-9]*)", code):
                if cell.startswith("#") or module in {"Obx", "Docu"} and not has_code(module):
                    continue                        # captions / document names
                seen.add(module)
                if not has_code(module):
                    missing.setdefault(module, set()).add(f"{menu.parent.parent.name}: {proc}")
bad = False
for module, where in sorted(missing.items()):
    if module in PENDING:
        print(f"pending {module}: {PENDING[module]}")
    else:
        bad = True
        print(f"MISSING {module}  ({', '.join(sorted(where))[:100]})")
print(f"{len(seen)} command modules referenced by {len(list(seed.glob('*/Rsrc/Menus.odc')))} menu files")
sys.exit(1 if bad else 0)
