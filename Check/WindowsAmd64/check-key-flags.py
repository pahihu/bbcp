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
assert re.search(r"WmKeydown\(wnd,\s*SHORT\(wParam\),\s*SHORT\(lParam\),\s*FALSE\)", native)
assert assignment(native) == original, "WmKeydown must not narrow INTEGER flags a second time"
assert re.search(r"contextCode\s*=\s*29;", native)
assert re.search(r"IF contextCode IN keystrokeFlags THEN.*?INCL\(b, Controllers.pick\)", native)
print("WinBackends key flags: original and x64 paths preserve Alt context bit 29")

# Custom menu shortcuts must stop at the application, not be processed again
# by USER32. Alt+Space remains an ordinary native system-menu request.
assert re.search(r"IF it # NIL THEN\s*h\.handled := TRUE; done := TRUE; StdMenuTool\.dir\.Execute\(it\)", native)
assert re.search(r"RETURN key\.handled\s*END WmKeydown", native)
assert re.search(r"done := WmKeydown\(wnd, SHORT\(wParam\), SHORT\(lParam\), FALSE\)", native)
assert re.search(r"\| WinApi\.WM_KEYUP, WinApi\.WM_SYSKEYUP:\s*done := wParam = WinApi\.VK_MENU", native)
assert re.search(r'\| WinApi\.WM_SYSCHAR:\s*done := \(29 IN BITS\(SHORT\(lParam\)\)\) & \(wParam # ORD\(" "\)\)', native)
print("WinBackends: custom menu key and translated system character are consumed")

# Alt+letter commands are resolved before TranslateMessage is called.
pre = native.split("PROCEDURE PretranslateMenuKey*", 1)[1].split("END PretranslateMenuKey;", 1)[0]
assert re.search(r"29 IN flags.*?GetKeyState\(WinApi.VK_MENU\)", pre, re.S)
assert 'name = "Oberon Doc"' in pre
assert re.search(r"RETURN WmKeydown\(msg.hwnd, SHORT\(msg.wParam\), SYSTEM.VAL\(INTEGER, flags\), TRUE\)", pre)
assert "IF ~done & ~h.shortcutOnly THEN" in native
init = read(repo / "Win/Mod64/Init.odc")
assert re.search(r"IF ~WinBackends.PretranslateMenuKey\(msg\) THEN\s*res_ := WinApi.TranslateMessage\(msg\);\s*ignored := WinApi.DispatchMessageW\(msg\)", init)
print("WinInit: Alt mnemonic is pretranslated before the native message pump")
