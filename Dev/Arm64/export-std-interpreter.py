#!/usr/bin/env python3
"""Prepare the original command interpreter for the native ARM64 backend."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Std/Mod/Interpreter.odc").replace("\ufffc", "")
end = "END StdInterpreter."
assert source.count(end) == 1
source = source[:source.index(end)+len(end)] + "\n"

# Materialize the dynamic concatenation in the original diagnostic path.
old = "VAR e, f: ARRAY 256 OF CHAR;"
assert source.count(old) == 1
source = source.replace(old, old + " msgText: ARRAY 512 OF CHAR; i,j: INTEGER;")
old = 'Dialog.ShowMsg(e + " " + f)'
assert source.count(old) == 1
source = source.replace(old, '''i := 0; WHILE e[i] # 0X DO msgText[i] := e[i]; INC(i) END;
                    msgText[i] := " "; INC(i);
                    j := 0; WHILE f[j] # 0X DO msgText[i] := f[j]; INC(i); INC(j) END;
                    msgText[i] := 0X;
                    Dialog.ShowMsg(msgText)''')
(Path(sys.argv[1]) / "StdInterpreter.cp").write_text(source, encoding="utf-8")
