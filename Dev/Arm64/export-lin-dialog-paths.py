#!/usr/bin/env python3
"""Extract the reusable original LinDialog file-selection path routines."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Lin/Mod/Dialog.odc").replace("\ufffc", "")

def procedure(name):
    start = source.index("PROCEDURE " + name + " (")
    end = "END " + name + ";"
    return source[start:source.index(end, start)+len(end)]

split = procedure("SplitFileName")
split = split.replace("SplitFileName (", "SplitFileName* (")
split = split.replace("HostFiles.FullName", "ARRAY OF CHAR")
# Do not return half a selection on truncation; preserve the filesystem root.
split = split.replace("len := LEN(s$);", "ASSERT(LEN(locName)>0);\n\t\tlen := LEN(s$);")
split = split.replace("IF (i = sepIdx) & (i < LEN(locName)) THEN locName[i] := 0X", """IF (sepIdx = 0) & (LEN(locName) > 1) THEN locName := "/"
                ELSIF (sepIdx > 0) & (i = sepIdx) & (i < LEN(locName)) THEN locName[i] := 0X""")
split = split.replace('name := s$; locName[0] := 0X', 'IF len < LEN(name) THEN name := s$ ELSE name := "" END; locName[0] := 0X')
split = split.replace("END SplitFileName;", """; IF name = "" THEN
            name := ""; locName := ""
        END
    END SplitFileName;""")
# Explicitly discard a basename if the directory could not be copied.
split = split.replace("ELSE locName[0] := 0X", "ELSE locName[0] := 0X; name[0] := 0X")
find = procedure("FindConverter").replace("FindConverter (", "FindConverter* (")
find = find.replace('i := l;', 'i := l-1;').replace('IF i > 0 THEN', 'IF (i > 0) & (l-i-1 < LEN(type)) THEN').replace('l-i,type', 'l-i-1,type')
out = """MODULE LinDialogPaths;
IMPORT Files, Converters, Strings;
CONST sepChar = "/";
""" + split + "\n\n" + find + "\nEND LinDialogPaths.\n"
(Path(sys.argv[1]) / "LinDialogPaths.cp").write_text(out, encoding="utf-8")
