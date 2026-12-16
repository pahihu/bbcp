#!/usr/bin/env python3
"""Prepare the direct backend for the original headless native frontend."""
from pathlib import Path
import re
import sys


def prepare(s, editor=False):
    def replace(old, new):
        nonlocal s
        assert s.count(old) == 1, old
        s = s.replace(old, new)

    def section(a, b, new):
        nonlocal s
        start = s.index(a)
        end = s.index(b, start)
        s = s[:start] + new + s[end:]

    replace("L := DevCPLarm64, C := DevCPCarm64, Files, Documents, Stores,\n\t\tUtf, StdLog, StdTextConv, TextModels, TextViews, TextMappers;",
            "L := DevCPLarm64, C := DevCPCarm64, Files, Utf, StdLog := DevCompilerLog;")
    replace("PROCEDURE Translate (source: TextModels.Model);", "PROCEDURE Translate;")
    replace("program: T.Node; reader: TextModels.Reader; p:", "program: T.Node; p:")
    replace("reader := source.NewReader(NIL); DevCPM.Init(reader,StdLog.text);", "")
    replace("DevCPB.typSize := typeSize; DevCPM.Close", "DevCPB.typSize := typeSize; IF ~DevCPM.noerr THEN DevCPM.ReportErrors END; DevCPM.Close")
    section("\tPROCEDURE CompileMode", "END DevCPVarm64.", """    PROCEDURE CompileOCFOptions* (sourceName: Files.Name; opt: SET): BOOLEAN;
        VAR loc: Files.Locator; f: Files.File;
    BEGIN
        failed:=FALSE; objectMode:=TRUE; compileOptions:=opt;
        loc:=Files.dir.This(""); f:=Files.dir.Old(loc,sourceName,TRUE);
        IF f=NIL THEN Error("cannot open source"); RETURN FALSE END;
        DevCPM.Init(f); Translate; f.Close;
        IF ~failed THEN
            IF interfaceMode THEN StdLog.String("arm64 interface translation complete "); StdLog.ShortString(interfaceName)
            ELSE StdLog.String("arm64 OCF translation complete") END; StdLog.Ln
        END;
        RETURN ~failed
    END CompileOCFOptions;

    PROCEDURE CompileOCF* (sourceName: Files.Name);
    VAR ok: BOOLEAN;
    BEGIN ok:=CompileOCFOptions(sourceName,defaultOptions) END CompileOCF;

    PROCEDURE CompileOCFChecked* (sourceName: Files.Name): BOOLEAN;
    BEGIN CompileOCF(sourceName); RETURN ~failed END CompileOCFChecked;

    PROCEDURE CompileTextOptions* (IN source: ARRAY OF CHAR; n: INTEGER; opt: SET): BOOLEAN;
    BEGIN
        ASSERT(opt - (defaultOptions + {oberonMode}) = {},20);
        failed:=FALSE; objectMode:=TRUE; compileOptions:=opt;
        DevCPM.InitText(source,n); Translate;
        RETURN ~failed
    END CompileTextOptions;

    PROCEDURE CompileTextChecked* (IN source: ARRAY OF CHAR; n: INTEGER): BOOLEAN;
    BEGIN RETURN CompileTextOptions(source,n,defaultOptions) END CompileTextChecked;

    PROCEDURE CompileStandalone* (sourceName: Files.Name; OUT result: C.Code);
        VAR loc: Files.Locator; f: Files.File;
    BEGIN
        result:=NIL; failed:=FALSE; objectMode:=FALSE; compileOptions:=defaultOptions;
        loc:=Files.dir.This(""); f:=Files.dir.Old(loc,sourceName,TRUE);
        IF f=NIL THEN Error("cannot open source"); RETURN END;
        DevCPM.Init(f); Translate; f.Close;
        IF ~failed THEN result:=code END
    END CompileStandalone;
""")
    if not editor:
        section("    PROCEDURE CompileTextOptions*", "    PROCEDURE CompileStandalone*", "")
        s = s.replace("PROCEDURE Translate;", "PROCEDURE Translate (source: Files.File);", 1)
        s = s.replace("\t\t\n\t\tp := T.processor;", "\t\tDevCPM.Init(source);\n\t\tp := T.processor;", 1)
        s = s.replace("DevCPM.Init(f); Translate; f.Close;", "Translate(f); f.Close;")
    s=re.sub(r"StdLog.String\(LONG\(([^()]*)\)\)", r"StdLog.ShortString(\1)", s)
    return s


if __name__ == "__main__":
    args = sys.argv[1:]
    force_editor = args[:1] == ["--editor"]
    if force_editor:
        args = args[1:]
    if len(args) != 2:
        raise SystemExit("Usage: prepare-native-backend.py [--editor] input.cp output.cp")
    source, out = map(Path, args)
    cpm = out.with_name("CPM.cp")
    editor = force_editor or (cpm.exists() and "PROCEDURE InitText*" in cpm.read_text())
    out.write_text(prepare(source.read_text(), editor))
