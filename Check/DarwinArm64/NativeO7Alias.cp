MODULE NativeO7Alias;
IMPORT NativeTestFonts, DevCompiler, DevCompilerLog, StdWindows, StdDialog, StdLog, StdTextConv, Converters, LinDialogLoc, Dialog, TextModels, TextMappers, Strings, Files;
TYPE Reporter = POINTER TO RECORD (Dialog.ShowHook) END;
PROCEDURE (h: Reporter) ShowParamMsg(IN str,p0,p1,p2: ARRAY OF CHAR);
BEGIN DevCompilerLog.String(str); DevCompilerLog.String(" "); DevCompilerLog.String(p0); DevCompilerLog.Ln END ShowParamMsg;
PROCEDURE (h: Reporter) ShowParamStatus(IN str,p0,p1,p2: ARRAY OF CHAR);
BEGIN END ShowParamStatus;
PROCEDURE Size(r: Files.Reader): INTEGER;
 VAR i,n,b: INTEGER; x: BYTE;
BEGIN
 n:=0;
 FOR i:=0 TO 3 DO
  r.ReadByte(x); ASSERT(~r.eof); b:=x; IF b<0 THEN INC(b,256) END;
  n:=n+ASH(b,8*i)
 END;
 RETURN n
END Size;
PROCEDURE Run*;
 VAR r: Reporter; err: BOOLEAN; t,l: TextModels.Model; reader: TextModels.Reader;
     s: ARRAY 2048 OF CHAR; i,n,p,csize,dsize: INTEGER; f: Files.File; fr: Files.Reader; scan: TextMappers.Scanner;
BEGIN
 StdWindows.Init; LinDialogLoc.Install; NEW(r); Dialog.SetShowHook(r);
 Converters.Register("StdDocuments.ImportDocument","StdDocuments.ExportDocument","","odc",{});
 StdTextConv.Install; DevCompiler.InitLogMarks;
 t:=TextModels.dir.NewFromString("O7");
 DevCompiler.BuildList(t,0,t.Length(),l,err); ASSERT(~err & (l#NIL));
 reader:=l.NewReader(NIL); reader.SetPos(0); n:=l.Length(); ASSERT(n<LEN(s));
 FOR i:=0 TO n-1 DO reader.ReadChar(s[i]) END; s[n]:=0X;
 Strings.Find(s,"O7Files2",0,p); ASSERT(p=0);
 DevCompiler.CompileList(l,0,l.Length(),err); ASSERT(~err);
 reader:=StdLog.text.NewReader(NIL); reader.SetPos(0); n:=StdLog.text.Length(); ASSERT(n<LEN(s));
 FOR i:=0 TO n-1 DO reader.ReadChar(s[i]) END; s[n]:=0X;
 Strings.Find(s,'"O7Files"',0,p); ASSERT(p>=0);
 f:=Files.dir.Old(Files.dir.This("O7/Code"),"Files.ocf",FALSE); ASSERT(f#NIL);
 fr:=f.NewReader(NIL); fr.SetPos(20); csize:=Size(fr); dsize:=Size(fr); f.Close;
 ASSERT(csize>0);
 scan.ConnectTo(StdLog.text); scan.SetPos(p+LEN('"O7Files"'));
 scan.Scan; ASSERT((scan.type=TextMappers.int)&(scan.int=csize));
 scan.Scan; ASSERT((scan.type=TextMappers.int)&(scan.int=dsize));
 scan.ConnectTo(NIL);
 DevCompilerLog.String(s); DevCompilerLog.Ln;
 f:=Files.dir.Old(Files.dir.This("O7/Code"),"Files2.ocf",FALSE); ASSERT(f=NIL);
 f:=Files.dir.Old(Files.dir.This("O7/Sym"),"Files.osf",FALSE); ASSERT(f#NIL); f.Close;
 f:=Files.dir.Old(Files.dir.This("O7/Sym"),"Files2.osf",FALSE); ASSERT(f=NIL);
 DevCompilerLog.String("Original O7/Mod/Files2.odc compiled as O7Files using subsystem list"); DevCompilerLog.Ln
END Run;
END NativeO7Alias.
