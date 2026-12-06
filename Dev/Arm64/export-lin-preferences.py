#!/usr/bin/env python3
"""Prepare original Linux registry, language and date hooks for GTK2 LP64."""
from pathlib import Path
from runpy import run_path
import re
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])

def replace(s, old, new, count=1):
    assert s.count(old) == count, old
    return s.replace(old, new)

def source(name):
    s = read(repo / "Lin/Mod" / (name + ".odc")).replace("\ufffc", "")
    end = "END Lin" + name + "."
    assert s.count(end) == 1
    return s[:s.index(end)+len(end)] + "\n"

s = source("Registry")
s = replace(s, "Files, Stores, Libc := LinLibc;", "Files, Stores, LinEnv, Utf, Log:=DevCompilerLog;")
start = s.index("\tPROCEDURE Msg (")
end = s.index("\tPROCEDURE LoadKV",start)
s = s[:start]+'''    PROCEDURE Msg(IN s: ARRAY OF CHAR);
    BEGIN IF debug THEN Log.String(s); Log.Ln END END Msg;

    PROCEDURE Join(IN a,b,c: ARRAY OF CHAR): POINTER TO ARRAY OF CHAR;
    VAR p: POINTER TO ARRAY OF CHAR; i: INTEGER;
        PROCEDURE Copy(IN x: ARRAY OF CHAR);
        VAR j: INTEGER;
        BEGIN j:=0; WHILE x[j]#0X DO p[i]:=x[j]; INC(i); INC(j) END END Copy;
    BEGIN
        NEW(p,LEN(a$)+LEN(b$)+LEN(c$)+1);
        i:=0; Copy(a); Copy(b); Copy(c); p[i]:=0X; RETURN p
    END Join;

    PROCEDURE RegistryLoc(): Files.Locator;
    VAR home: ARRAY 256 OF CHAR; res: INTEGER; path: POINTER TO ARRAY OF CHAR;
    BEGIN
        LinEnv.GetParFrom(0,0,"HOME",home,res);
        IF (res#0) OR (home="") THEN RETURN NIL END;
        path:=Join(home,"/.",Dialog.appName);
        IF LEN(path^$)>=LEN(Files.Name) THEN RETURN NIL END;
        RETURN Files.dir.This(path^)
    END RegistryLoc;

'''+s[end:]
s = replace(s, "ss: Libc.PtrSTR; ", "", 2)
old = '''ss := Libc.getenv("HOME");
		IF ss # NIL THEN
			(* TODO: encoding translation *)
			loc := Files.dir.This(ss + "/."+Dialog.appName);'''
s = replace(s,old,"loc := RegistryLoc();\n\t\tIF loc # NIL THEN",2)
s = replace(s,'Msg(SHORT("LinRegistry.LoadKV: found: " + key + ": " + v))','Msg(Join("LinRegistry.LoadKV: found: ", key, Join(": ",v,"")^)^)')
s = replace(s,'Msg(SHORT("LinRegistry.LoadKV: ~found: " + key))','Msg(Join("LinRegistry.LoadKV: ~found: ",key,"")^)')
s = replace(s,'Msg(SHORT("LinRegistry: written: " + key + ": " + val))','Msg(Join("LinRegistry: written: ",key,Join(": ",val,"")^)^)')
s = replace(s,'Msg(SHORT("LinRegistry: ~modified: " + key + ": " + val))','Msg(Join("LinRegistry: ~modified: ",key,Join(": ",val,"")^)^)')
# Avoid truncation and fixed buffers being overrun by data written by this hook.
s = replace(s,'str := v$; res := 0;', 'IF LEN(v$)<LEN(str) THEN str := v$; res := 0 ELSE res := 1 END;')
s = replace(s,'SaveKV(key, str)','IF (LEN(key$)<LEN(Key))&(LEN(str$)<LEN(Val)) THEN SaveKV(key, str) END')
s = replace(s, "var: RECORD (Meta.Value) cmd: Kernel.Name END;",
    "var: RECORD (Meta.Value) cmd: Kernel.Name END; modName: Kernel.Name; decodeRes: INTEGER;")
s = replace(s, "Meta.Lookup(m.name$, module);",
    "Utf.Utf8ToString(m.name,modName,decodeRes); ASSERT(decodeRes=0); Meta.Lookup(modName, module);")
(out/"LinRegistry.cp").write_text(s,encoding="utf-8")

s = source("Lang")
s = replace(s,"IMPORT Dialog, Libc := LinLibc, StdRegistry;","IMPORT Dialog, LinEnv, StdRegistry;")
s = replace(s,"env: Libc.PtrSTR;", "env: ARRAY 128 OF CHAR; res: INTEGER;")
s = replace(s,"(x: SHORTCHAR): BOOLEAN;", "(x: CHAR): BOOLEAN;")
s = replace(s,'env := Libc.getenv("LANG");\n\t\tIF env # NIL THEN','LinEnv.GetParFrom(0,0,"LANG",env,res);\n\t\tIF res=0 THEN')
s = replace(s,'country[j] := env[i];','country[j] := SHORT(env[i]);')
s = replace(s,'enc[j] := env[i];','enc[j] := SHORT(env[i]);')
(out/"LinLang.cp").write_text(s,encoding="utf-8")

s = source("Dates")
s = replace(s,"Libc := LinLibc", "Libc := DarwinDateNative")
s = replace(s,"Libc.time(NIL)", "Libc.time(0)",3)
s = replace(s,"Libc.localtime(time)", "Libc.localtime(SYSTEM.ADR(time))",2)
s = replace(s,"Libc.gmtime(time)", "Libc.gmtime(SYSTEM.ADR(time))")
s = replace(s,"Libc.strftime(sstr, LEN(sstr)", "Libc.strftime(SYSTEM.ADR(sstr[0]), LEN(sstr)",6)
s = replace(s,"tm.tm_year := d.year", "tm.tm_sec:=0; tm.tm_min:=0; tm.tm_hour:=0; tm.tm_yday:=0; tm.tm_isdst:=0; tm.tm_gmtoff:=0; tm.tm_zone:=0;\n        tm.tm_year := d.year")
s = replace(s,"tm.tm_hour := t.hour;", "tm.tm_mday:=1; tm.tm_mon:=0; tm.tm_year:=70; tm.tm_wday:=4; tm.tm_yday:=0; tm.tm_isdst:=0; tm.tm_gmtoff:=0; tm.tm_zone:=0;\n        tm.tm_hour := t.hour;")
(out/"LinDates.cp").write_text(s,encoding="utf-8")
