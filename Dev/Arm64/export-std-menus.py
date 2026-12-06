#!/usr/bin/env python3
"""Prepare original shared StdMenus for the native ARM64 compiler."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Std/Mod/Menus.odc").replace("\ufffc", "")
end = "END StdMenus."
assert source.count(end) == 1
source = source[:source.index(end)+len(end)] + "\n"
source = source.replace("\tTYPE", "\tTYPE Joined = POINTER TO ARRAY OF CHAR;", 1)
source = source.replace("\tPROCEDURE", """    PROCEDURE Join3(IN a,b,c: ARRAY OF CHAR): Joined;
        VAR p: Joined; i: INTEGER;
        PROCEDURE Copy(IN x: ARRAY OF CHAR);
            VAR j: INTEGER;
        BEGIN j:=0; WHILE x[j]#0X DO p[i]:=x[j]; INC(i); INC(j) END
        END Copy;
    BEGIN
        NEW(p,LEN(a$)+LEN(b$)+LEN(c$)+1); i:=0;
        Copy(a); Copy(b); Copy(c); p[i]:=0X; RETURN p
    END Join3;

\tPROCEDURE""", 1)
for old,new in (
    ('"Ctrl+" + str$', 'Join3("Ctrl+",str,"")^$'),
    ('"Ctrl+Shift" + str$', 'Join3("Ctrl+Shift",str,"")^$'),
    ('"Unrecognized shortcut: " + it.shortcut + str', 'Join3("Unrecognized shortcut: ",it.shortcut,str)^'),
    ('metricsStr + " " + byteStr + " | " + actionsStr + " "',
     'Join3(Join3(metricsStr," ",byteStr)^," | ",Join3(actionsStr," ","")^)^$'),
):
    assert source.count(old) == 1, old
    source = source.replace(old,new)
(Path(sys.argv[1]) / "StdMenus.cp").write_text(source, encoding="utf-8")
