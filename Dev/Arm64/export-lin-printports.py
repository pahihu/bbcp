#!/usr/bin/env python3
"""Export the original shared Cairo print rider."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Lin/Mod/PrintPorts.odc").replace("\ufffc", "")
# Pass the tagged array itself, not the string-value designator, to
# the original IN open-array methods.
assert source.count("wide^$, font)") == 2
source = source.replace("wide^$, font)", "wide^, font)")
assert source.count("prefix^$") == 1
source = source.replace("prefix^$", "prefix^")
# The copied prefixes are C-style CP strings; make their terminator explicit.
old = "NEW(prefix, index+1); FOR i := 0 TO index-1 DO prefix[i] := text[i] END;"
assert source.count(old) == 1
source = source.replace(old, old + " prefix[index] := 0X;")
old = "NEW(wide, LEN(text)); FOR i := 0 TO LEN(text$)-1 DO wide[i] := text[i] END;"
assert source.count(old) == 2
source = source.replace(old, old + " wide[LEN(text$)] := 0X;")
(Path(sys.argv[1]) / "LinPrintPorts.cp").write_text(source, encoding="utf-8")
