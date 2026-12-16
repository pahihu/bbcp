#!/usr/bin/env python3
"""Check that the actual non-MDI ODC key handler preserves the LPARAM flags."""
import pathlib
import re
import sys

repo = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(repo / "Dev" / "Arm64"))
from importlib import import_module

read = import_module("export-foundation").read


def source(variant):
    cp = read(repo / "Win" / variant / "Backends.odc")
    return re.sub(r"\(\*.*?\*\)", "", cp, flags=re.S)


def assignment(cp):
    handler = cp.split("PROCEDURE WmKeydown (", 1)[1].split("END WmKeydown;", 1)[0]
    assert re.search(r"wParam,\s*lParam:\s*INTEGER", handler)
    return re.search(r"key\.keystrokeFlags\s*:=\s*([^;]+);", handler)[1].strip()


original = assignment(source("Mod"))
native = source("Mod64")
assert original == "BITS(lParam)"
assert re.search(r"WmKeydown\(wnd,\s*SHORT\(wParam\),\s*SHORT\(lParam\)\)", native)
assert assignment(native) == original, "WmKeydown must not narrow INTEGER flags a second time"
assert re.search(r"contextCode\s*=\s*29;", native)
assert re.search(r"IF contextCode IN keystrokeFlags THEN.*?INCL\(b, Controllers.pick\)", native)
print("WinBackends key flags: original and x64 paths preserve Alt context bit 29")
