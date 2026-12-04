#!/usr/bin/env python3
"""Prepare the direct backend for the original headless native frontend."""
from pathlib import Path
import re
import sys


def prepare(s):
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
    replace("PROCEDURE Translate (source: TextModels.Model);", "PROCEDURE Translate (source: Files.File);")
    replace("program: T.Node; reader: TextModels.Reader; p:", "program: T.Node; p:")
    replace("reader := source.NewReader(NIL); DevCPM.Init(reader,StdLog.text);", "DevCPM.Init(source);")
    replace("DevCPB.typSize := typeSize; DevCPM.Close", "DevCPB.typSize := typeSize; IF ~DevCPM.noerr THEN DevCPM.ReportErrors END; DevCPM.Close")
    section("\tPROCEDURE CompileMode", "END DevCPVarm64.", """    PROCEDURE CompileOCF* (sourceName: Files.Name);
        VAR loc: Files.Locator; f: Files.File;
    BEGIN
        failed:=FALSE; objectMode:=TRUE;
        loc:=Files.dir.This(""); f:=Files.dir.Old(loc,sourceName,TRUE);
        IF f=NIL THEN Error("cannot open source"); RETURN END;
        Translate(f); f.Close;
        IF ~failed THEN
            IF interfaceMode THEN StdLog.String("arm64 interface translation complete "); StdLog.ShortString(interfaceName)
            ELSE StdLog.String("arm64 OCF translation complete") END; StdLog.Ln
        END
    END CompileOCF;

    PROCEDURE CompileOCFChecked* (sourceName: Files.Name): BOOLEAN;
    BEGIN CompileOCF(sourceName); RETURN ~failed END CompileOCFChecked;

    PROCEDURE CompileStandalone* (sourceName: Files.Name; OUT result: C.Code);
        VAR loc: Files.Locator; f: Files.File;
    BEGIN
        result:=NIL; failed:=FALSE; objectMode:=FALSE;
        loc:=Files.dir.This(""); f:=Files.dir.Old(loc,sourceName,TRUE);
        IF f=NIL THEN Error("cannot open source"); RETURN END;
        Translate(f); f.Close;
        IF ~failed THEN result:=code END
    END CompileStandalone;
""")
    s=re.sub(r"StdLog.String\(LONG\(([^()]*)\)\)", r"StdLog.ShortString(\1)", s)
    return s


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("Usage: prepare-native-backend.py input.cp output.cp")
    Path(sys.argv[2]).write_text(prepare(Path(sys.argv[1]).read_text()))
