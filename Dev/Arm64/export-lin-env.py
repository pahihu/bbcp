#!/usr/bin/env python3
"""Reuse LinEnv's option parser with the canonical native Kernel BootInfo."""
from pathlib import Path
from runpy import run_path
import sys
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Lin/Mod/Env.odc").replace("\ufffc", "")
end = "END LinEnv."
assert source.count(end) == 1
source = source[:source.index(end)+len(end)]+"\n"

def replace(old, new, count=1):
    global source
    assert source.count(old) == count, old
    source = source.replace(old, new)

replace("IMPORT Utf, HostKernel := LinKernel, Libc := LinLibc;",
        "IMPORT SYSTEM, Utf, Kernel, Host := DarwinEnvNative;")
replace("PROCEDURE GetEnv (", """(* The C string is borrowed; copy it before passing to the tagged
       Utf interface, and never dereference a NIL C pointer. *)
    PROCEDURE Decode(p: SYSTEM.ADDRESS; OUT val: ARRAY OF CHAR; OUT res: INTEGER);
        VAR n,i: INTEGER; ch: SHORTCHAR; bytes: POINTER TO ARRAY OF SHORTCHAR;
    BEGIN
        ASSERT(p # 0); ASSERT(LEN(val) > 0);
        n := 0; SYSTEM.GET(p, ch);
        WHILE ch # 0X DO INC(n); SYSTEM.GET(p+n, ch) END;
        NEW(bytes, n+1);
        FOR i := 0 TO n-1 DO SYSTEM.GET(p+i, bytes[i]) END;
        bytes[n] := 0X;
        Utf.Utf8ToString(bytes^, val, res)
    END Decode;

    PROCEDURE GetEnv (""")
replace("Libc.PtrSTR", "Host.CString")
replace("Libc.getenv(sbuf)", "Host.GetEnv(SYSTEM.ADR(sbuf[0]))")
replace("Utf.Utf8ToString(p$, val, res)", "Decode(SYSTEM.VAL(SYSTEM.ADDRESS,p), val, res)")
replace("PROCEDURE GetCmdLineArg (i: INTEGER;", "PROCEDURE GetCmdLineArg (argc: INTEGER; argv: SYSTEM.ADDRESS; i: INTEGER;")
replace("OUT val: ARRAY OF CHAR; OUT res: INTEGER);\n\tBEGIN\n\t\tIF ~((0 <= i) & (i < HostKernel.argc)) THEN",
        "OUT val: ARRAY OF CHAR; OUT res: INTEGER);\n        VAR p: SYSTEM.ADDRESS;\n\tBEGIN\n\t\tIF ~((0 <= i) & (i < argc)) OR (argv = 0) THEN")
replace("Utf.Utf8ToString(HostKernel.argv[i]$, val, res);",
        "SYSTEM.GET(argv+8L*i,p); ASSERT(p # 0); Decode(p,val,res);")
replace("PROCEDURE GetPar* (", """PROCEDURE Join(IN a,b,c: ARRAY OF CHAR): POINTER TO ARRAY OF CHAR;
        VAR p: POINTER TO ARRAY OF CHAR; i: INTEGER;
        PROCEDURE Copy(IN s: ARRAY OF CHAR);
            VAR j: INTEGER;
        BEGIN j:=0; WHILE s[j]#0X DO p[i]:=s[j]; INC(i); INC(j) END
        END Copy;
    BEGIN
        NEW(p,LEN(a$)+LEN(b$)+LEN(c$)+1); i:=0;
        Copy(a); Copy(b); Copy(c); p[i]:=0X; RETURN p
    END Join;

    PROCEDURE GetParFrom* (argc: INTEGER; argv: SYSTEM.ADDRESS; """)
replace("GetCmdLineArg(i,", "GetCmdLineArg(argc, argv, i,", 3)
replace('buf = "-" + key', 'buf$ = Join("-",key,"")^$')
replace('SubStr(buf, "--" + key + "=")', 'SubStr(buf, Join("--",key,"=")^)')
replace("res := -1; i := 1;", "ASSERT(LEN(val)>0); res := -1; i := 1;")
replace("END GetPar;", """END GetParFrom;

    PROCEDURE GetPar* (IN key: ARRAY OF CHAR; OUT val: ARRAY OF CHAR; OUT res: INTEGER);
    BEGIN
        IF Kernel.bootInfo # NIL THEN
            GetParFrom(Kernel.bootInfo.argc, SYSTEM.VAL(SYSTEM.ADDRESS,Kernel.bootInfo.argv), key, val, res)
        ELSE GetParFrom(0,0,key,val,res)
        END
    END GetPar;""")
(Path(sys.argv[1]) / "LinEnv.cp").write_text(source, encoding="utf-8")
