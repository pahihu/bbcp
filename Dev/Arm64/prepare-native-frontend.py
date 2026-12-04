"""Prepare original compiler sources for a headless native CP compiler.

Adapt editor-facing source input and diagnostics, filename concatenation,
scanner dependencies, explicit bit arithmetic, and the native OCF writer
host services. Preserve the frontend algorithms and serialized file format.
"""
from pathlib import Path
import sys
root = Path(sys.argv[1])
p = root / "CPM.cp"
s = p.read_text()

def replace(old, new):
    global s
    assert s.count(old) == 1, old
    s = s.replace(old, new)

def section(a,b,new):
    global s
    start = s.index(a)
    end = s.index(b,start)
    s = s[:start]+new+s[end:]

replace("IMPORT SYSTEM, Files, Stores, Models, TextModels, StdLog, DevMarkers, Dialog, Utf, Librarian;",
        "IMPORT SYSTEM, Files, StdLog := DevCompilerLog, Utf, Librarian;")
replace("in: TextModels.Reader;", "in: POINTER TO ARRAY OF CHAR;")
replace("lineReader: TextModels.Reader;\n\t\tlineNum: INTEGER;", "")
section("\tPROCEDURE Init* (source:", "\n(*\n\tPROCEDURE LoWord", '''\tPROCEDURE Init* (source: Files.File);
        VAR bytes: POINTER TO ARRAY OF SHORTCHAR; r: Files.Reader; b: BYTE; i,n,res: INTEGER;
    BEGIN
        ASSERT(source # NIL);
        n := source.Length(); ASSERT((n>=0)&(n<1000000H));
        NEW(bytes,n+1); NEW(in,n+1); r := source.NewReader(NIL);
        FOR i := 0 TO n-1 DO
            r.ReadByte(b); ASSERT(~r.eof); ASSERT(b#0); bytes[i]:=SHORT(CHR(b MOD 256))
        END;
        bytes[n]:=0X;
        Utf.Utf8ToString(bytes^,in^,res);
        noerr:=TRUE; options:={}; curpos:=0; errpos:=0; lastpos:=-11; errors:=0;
        IF res#0 THEN err(3) END
    END Init;

    PROCEDURE Close*;
    BEGIN
        IF oldSymFile#NIL THEN oldSymFile.Close END;
        IF symFile#NIL THEN symFile.Close END;
        IF objFile#NIL THEN objFile.Close END;
        oldSymFile:=NIL; inSym:=NIL; symFile:=NIL; outSym:=NIL;
        objFile:=NIL; outObj:=NIL; in:=NIL
    END Close;

    PROCEDURE Get* (VAR ch: CHAR);
    BEGIN
        IF (curpos<LEN(in^)) & (in[curpos]#0X) THEN
            ch:=in[curpos]; INC(curpos);
            IF ch=0AX THEN ch:=0DX END
        ELSE ch:=Eot
        END
    END Get;

    PROCEDURE LineOf* (pos: INTEGER): INTEGER;
        VAR i,n: INTEGER;
    BEGIN
        n:=0; FOR i:=0 TO MIN(pos, LEN(in^))-1 DO
            IF (in[i]=0AX) OR (in[i]=0DX) & ((i+1=LEN(in^)) OR (in[i+1]#0AX)) THEN INC(n) END
        END; RETURN n
    END LineOf;
''')
# The record overlay is machine-independent semantically, but current ARM64
# backend does not lower aggregate VAL. Use equivalent scalar bit operations.
section("\t(* portable: VAL-overlay", "\t(* sysflag control", '''    PROCEDURE LoWord(r: REAL): INTEGER;
        VAR x: INTEGER; a: SYSTEM.ADDRESS;
    BEGIN a:=SYSTEM.ADR(r); IF ~LEHost THEN INC(a,4) END; SYSTEM.GET(a,x); RETURN x END LoWord;

    PROCEDURE HiWord(r: REAL): INTEGER;
        VAR x: INTEGER; a: SYSTEM.ADDRESS;
    BEGIN a:=SYSTEM.ADR(r); IF LEHost THEN INC(a,4) END; SYSTEM.GET(a,x); RETURN x END HiWord;

    PROCEDURE Compound(lo,hi: INTEGER): REAL;
        VAR r: REAL; a: SYSTEM.ADDRESS;
    BEGIN
        a:=SYSTEM.ADR(r);
        IF LEHost THEN SYSTEM.PUT(a,lo); SYSTEM.PUT(a+4,hi)
        ELSE SYSTEM.PUT(a,hi); SYSTEM.PUT(a+4,lo) END;
        RETURN r
    END Compound;

''')
section("\tPROCEDURE LogWPar*", "\tPROCEDURE LogWNum*", '''    PROCEDURE LogWPar* (IN key: ARRAY OF CHAR; IN p0,p1: ARRAY OF SHORTCHAR);
        VAR a,b: ARRAY 256 OF CHAR; res: INTEGER;
    BEGIN
        Utf.Utf8ToString(p0,a,res); Utf.Utf8ToString(p1,b,res);
        StdLog.String(key); StdLog.Char(" "); StdLog.String(a); StdLog.Char(" "); StdLog.String(b)
    END LogWPar;

''')
section("\tPROCEDURE InsertMarks*", "\t(* fingerprinting *)", '''    PROCEDURE ReportErrors*;
        VAR i: INTEGER;
    BEGIN
        FOR i:=0 TO MIN(errors,maxErrors)-1 DO
            StdLog.String("compiler diagnostic "); StdLog.Int(errNo[i]);
            StdLog.String(" at "); StdLog.Int(errPos[i]); StdLog.Ln
        END
    END ReportErrors;

''')
# No GUI confirmation in the headless compiler; deliberate replace of outputs.
replace('symFile.Register(SymFName, "", Files.ask, res);','symFile.Register(SymFName, "", Files.dontAsk, res); IF res#0 THEN err(153); symFile.Close END;')
replace('objFile.Register(ObjFName, "", Files.ask, res);','objFile.Register(ObjFName, "", Files.dontAsk, res); IF res#0 THEN err(153); objFile.Close END;')
# Avoid unchecked reinterpretation as an arbitrarily large fixed byte array.
section("\tPROCEDURE ObjWBytes*", "\tPROCEDURE ObjLen*", '''    PROCEDURE ObjWBytes* (IN bytes: ARRAY OF SHORTCHAR; n: INTEGER);
        VAR i: INTEGER;
    BEGIN ASSERT((n>=0)&(n<=LEN(bytes))); FOR i:=0 TO n-1 DO ObjW(bytes[i]) END END ObjWBytes;

''')
# CRC uses 32-bit modular arithmetic, not checked signed multiplication.
# State the wrapping explicitly using the original polynomial and bit shifts.
s=s.replace("x * 1000000H", "SYSTEM.LSH(x,24)")
s=s.replace("fp * 256", "SYSTEM.LSH(fp,8)")
s=s.replace("c * 256", "SYSTEM.LSH(c,8)")
s=s.replace("c * 2", "SYSTEM.LSH(c,1)")
# Serialized bytes/halfwords are bit patterns. Do not disable range checks
# for the rest of the compiler to accommodate deliberate truncation.
s=s.replace("SHORT(SHORT(i MOD 256))", "ByteBits(i)")
s=s.replace("SHORT(SHORT(i DIV 256))", "ByteBits(i DIV 256)")
s=s.replace("SHORT(ORD(ch))", "ByteBits(ORD(ch))")
s=s.replace("SHORT(CHR(b))", "SHORT(CHR(b MOD 256))")
s=s.replace("SHORT(i MOD 65536)", "HalfBits(i)")
idx=s.index("\tPROCEDURE WriteLInt")
s=s[:idx]+"""    PROCEDURE ByteBits(i: INTEGER): BYTE;
    BEGIN RETURN SHORT(SHORT((i+128) MOD 256-128)) END ByteBits;

    PROCEDURE HalfBits(i: INTEGER): SHORTINT;
    BEGIN RETURN SHORT((i MOD 65536+32768) MOD 65536-32768) END HalfBits;

"""+s[idx:]
# Avoid possible overflow in ByteBits when used with a full INTEGER.
s=s.replace("(i+128) MOD 256", "(i MOD 256+128) MOD 256")
p.write_text(s)

# Preserve the original librarian and subsystem splitting, replace only
# concatenation with the canonical Files filename construction service.
p=root/"Librarian.cp"
s=p.read_text()
replace("head, tail: ARRAY 256 OF CHAR; fi: Files.FileInfo;", "head, tail: Files.Name; fi: Files.FileInfo;")
replace('name := tail + ".ocf"', 'Files.dir.GetFileName(tail,"ocf",name)')
replace('name := tail + ".osf"', 'Files.dir.GetFileName(tail,"osf",name)')
s=s.replace('name := tail + ".odc"', 'Files.dir.GetFileName(tail,"odc",name)')
replace('name := tail + ".cp"', 'Files.dir.GetFileName(tail,"cp",name)')
replace('IF FileExists(fi, tail + ".odc") THEN', 'Files.dir.GetFileName(tail,"odc",name); IF FileExists(fi,name) THEN')
replace('ELSIF FileExists(fi, tail + ".cp") THEN','ELSE Files.dir.GetFileName(tail,"cp",name); IF FileExists(fi,name) THEN')
replace('''			END
		ELSIF StartsWith(cat, "Sym")''','''			END END
		ELSIF StartsWith(cat, "Sym")''')
p.write_text(s)

# Scanner needs only these portable procedures from Math and Strings.
# Give the subsets separate module names; do not advertise a complete Math
# or Strings interface or replace the original runtime modules.
def procedure(source, name):
    a = source.index("\tPROCEDURE "+name+"*")
    b = source.index("END "+name+";",a)+len("END "+name+";")
    return source[a:b]
math=(root/"Math.cp").read_text()
strings=(root/"Strings.cp").read_text()
(root/"ScannerMath.cp").write_text("MODULE DevScannerMath;\n"+procedure(math,"IntPower")+"\nEND DevScannerMath.\n")
(root/"ScannerChars.cp").write_text("MODULE DevScannerChars;\n"+procedure(strings,"IsAlpha")+"\n"+procedure(strings,"IsIdent")+"\nEND DevScannerChars.\n")
p=root/"CPS.cp"
s=p.read_text()
replace("IMPORT SYSTEM, Math, Strings, Utf, DevCPM, DevCPT;", "IMPORT SYSTEM, Math := DevScannerMath, Strings := DevScannerChars, Utf, DevCPM, DevCPT;")
p.write_text(s)
# Scalar memory overlay for the existing hex-real scanner; keep the
# original bit representation and explicit wrapping of hex mantissas.
replace("realval := SYSTEM.VAL(REAL, arr);","SYSTEM.GET(SYSTEM.ADR(arr[0]),realval);")
s=s.replace("intval*10H", "SYSTEM.LSH(intval,4)").replace("intval * 10H", "SYSTEM.LSH(intval,4)").replace("a*10H", "SYSTEM.LSH(a,4)")
p.write_text(s)

# Native writer does not import the x86 unwind emitter. Its date adapter
# supplies the real host timestamp without requiring the editor Dates hook.
p=root/"CPEarm64.cp"
s=p.read_text()
replace("IMPORT SYSTEM, Dates, DevCPM, DevCPT, DevCPUnwind;", "IMPORT SYSTEM, Dates := DevCompilerDates, DevCPM, DevCPT;")
replace("IF processor = 12 THEN DevCPUnwind.Write END;", "ASSERT(processor=13);")
replace("a := SYSTEM.VAL(A, con.realval);", "SYSTEM.GET(SYSTEM.ADR(con.realval),a[0]); SYSTEM.GET(SYSTEM.ADR(con.realval)+4,a[1]);")
p.write_text(s)
# Use scalar bit extraction rather than aggregate VAL for constant output.
replace("r := SHORT(b.realval); a4 := SYSTEM.VAL(A4, r);",
        "r := SHORT(b.realval); FOR i:=0 TO 3 DO SYSTEM.GET(SYSTEM.ADR(r)+i,a4[i]) END;")
replace("a8 := SYSTEM.VAL(A8, b.realval);",
        "FOR i:=0 TO 7 DO SYSTEM.GET(SYSTEM.ADR(b.realval)+i,a8[i]) END;")
s=s.replace("SHORT(CHR(x DIV 256))", "SHORT(CHR(x DIV 256 MOD 256))").replace("SHORT(CHR(x))", "SHORT(CHR(x MOD 256))")
p.write_text(s)

# Headless source adapter for the complete direct backend. Keep the same
# parser, allocation and code generator as the hosted entry point.
p=root/"CPVarm64.cp"
s=p.read_text()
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
import re
s=re.sub(r"StdLog.String\(LONG\(([^()]*)\)\)", r"StdLog.ShortString(\1)", s)
p.write_text(s)
