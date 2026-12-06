#!/usr/bin/env python3
"""Export the original Console and adapt LinConsole to fixed LP64 libc calls."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])

def source(directory, name, module):
    s = read(repo / directory / "Mod" / (name + ".odc")).replace("\ufffc", "")
    end = "END " + module + "."
    assert s.count(end) == 1
    return s[:s.index(end) + len(end)] + "\n"

def replace(old, new):
    global s
    assert s.count(old) == 1, old
    s = s.replace(old, new)

(out / "Console.cp").write_text(source("System", "Console", "Console"), encoding="utf-8")
s = source("Lin", "Console", "LinConsole")
replace("IMPORT Console, Utf, Libc := LinLibc;", "IMPORT SYSTEM, Console, Utf, Libc := DarwinConsoleNative;")
replace("input: Libc.PtrFILE;", "input, output: Libc.Stream;")
replace("str: Libc.PtrSTR;", "str: SYSTEM.ADDRESS;")
replace("Libc.fgets(ss, LEN(ss), input)", "Libc.GetLine(SYSTEM.ADR(ss[0]), LEN(ss), input)")
replace("(str # NIL)", "(str # 0)")
replace("ss: ARRAY 128 OF SHORTCHAR;", "ss: ARRAY 3 * 64 + 1 OF SHORTCHAR; written: LONGINT;")
start = s.index("\t\t\tIF res # 0 THEN")
end = s.index("\n\t\tEND", start)
s = s[:start] + """            ASSERT(res=0);
            written:=Libc.Put(SYSTEM.ADR(ss[0]),1,LEN(ss$),output);
            ASSERT(written=LEN(ss$));
            res:=Libc.Flush(output); ASSERT(res=0)""" + s[end:]
replace("BEGIN\n\t\tPrintf(0AX, 1)", "VAR s: ARRAY 1 OF CHAR;\n\tBEGIN\n\t\ts[0]:=0AX; Printf(s,1)")
start = s.index("\tPROCEDURE Init;")
s = s[:start] + """    PROCEDURE OpenStream(fd: INTEGER; IN mode: ARRAY OF SHORTCHAR): Libc.Stream;
    VAR copy,res: INTEGER; stream: Libc.Stream;
    BEGIN
        copy:=Libc.Dup(fd); ASSERT(copy>=0,100);
        stream:=Libc.Open(copy,SYSTEM.ADR(mode[0]));
        IF stream=0 THEN res:=Libc.CloseFd(copy); ASSERT(stream#0,100) END;
        RETURN stream
    END OpenStream;

    PROCEDURE Init;
    BEGIN
        input:=OpenStream(0,"rb");
        output:=OpenStream(1,"wb");
        NEW(cons); Console.SetConsole(cons)
    END Init;

    PROCEDURE Close;
    VAR res: INTEGER;
    BEGIN
        (* Close only our duplicated descriptors, never the process stdio. *)
        IF input#0 THEN res:=Libc.Close(input); input:=0 END;
        IF output#0 THEN res:=Libc.Close(output); output:=0 END
    END Close;

BEGIN
    Init
CLOSE
    Close
END LinConsole.
"""
(out / "LinConsole.cp").write_text(s, encoding="utf-8")
