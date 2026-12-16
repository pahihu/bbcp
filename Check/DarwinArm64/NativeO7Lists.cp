MODULE NativeO7Lists;
IMPORT SYSTEM, Kernel, DarwinPlatformHooks, NativeTestFonts, TextModels, StdWindows, Dialog, LinDialogLoc, Converters, DevCommanders, O7ARMv6MP, O7ARMv7MP, O7S, NativeO7ListData, StdLog, Log:=DevCompilerLog;
TYPE Reporter = POINTER TO RECORD (Dialog.ShowHook) END;
VAR trapped: BOOLEAN;
PROCEDURE (h: Reporter) ShowParamMsg(IN s,p0,p1,p2: ARRAY OF CHAR);
BEGIN Log.String(s); Log.Ln END ShowParamMsg;
PROCEDURE (h: Reporter) ShowParamStatus(IN s,p0,p1,p2: ARRAY OF CHAR);
BEGIN Log.String(s); Log.Ln END ShowParamStatus;
PROCEDURE Dump;
VAR r: TextModels.Reader; c: CHAR; i,n: INTEGER;
BEGIN r:=StdLog.text.NewReader(NIL); n:=StdLog.text.Length(); FOR i:=0 TO n-1 DO r.ReadChar(c); IF c=TextModels.line THEN Log.Ln ELSE Log.Char(c) END END; Log.Ln END Dump;
PROCEDURE Viewer;
VAR pc,sp,fp,v: SYSTEM.ADDRESS; num,off,last: INTEGER; rec: BOOLEAN; m: Kernel.Module; name: Kernel.Name; proc: Kernel.Utf8Name; ref: SYSTEM.ADDRESS;
BEGIN trapped:=TRUE; DarwinPlatformHooks.GetTrapInfo(pc,sp,fp,num,v,rec); Log.String("TRAP "); Log.Int(num); Log.Ln;
 Kernel.SearchProcVar(pc,m,off); IF m#NIL THEN Kernel.GetModName(m,name); Log.String(name); Log.String(" offset "); Log.Int(off); Log.String(" source "); Log.Int(Kernel.SourcePos(m,off)); Log.Ln;
 ref:=m.refs; REPEAT Kernel.GetRefProc(ref,last,proc) UNTIL (last=0) OR (last>off); IF last#0 THEN Log.String(LONG(proc)); Log.Ln END END
END Viewer;
PROCEDURE Compile(a,b,c: SYSTEM.ADDRESS);
BEGIN IF a=6 THEN O7ARMv6MP.Compile ELSE O7ARMv7MP.Compile END END Compile;
PROCEDURE Setup;
VAR h: Reporter;
BEGIN
 StdWindows.Init; LinDialogLoc.Install; NEW(h); Dialog.SetShowHook(h);
 Converters.Register("StdDocuments.ImportDocument","StdDocuments.ExportDocument","","odc",{})
END Setup;
PROCEDURE Test(which: INTEGER);
VAR p: DevCommanders.Par; w: TextModels.Writer;
BEGIN
 StdLog.text.Delete(0,StdLog.text.Length());
 NEW(p); p.text:=TextModels.dir.New(); w:=p.text.NewWriter(NIL);
 NativeO7ListData.Fill(w,which);
 p.beg:=0; p.end:=p.text.Length(); DevCommanders.par:=p;
 trapped:=FALSE; Kernel.InstallTrapViewer(Viewer); Kernel.Try(Compile,which,0,0); Kernel.InstallTrapViewer(NIL);
 Dump; Log.String("ARMv"); Log.Int(which); Log.String("M errors: "); Log.Int(O7S.errcnt); Log.Ln;
 ASSERT(~trapped & (DevCommanders.par=NIL)&(O7S.errcnt=0));
END Test;
PROCEDURE V6*; BEGIN Setup; Test(6) END V6;
PROCEDURE V7*; BEGIN Setup; Test(7) END V7;
PROCEDURE Both*; BEGIN Setup; Test(6); Test(7) END Both;
PROCEDURE Warm*; BEGIN Setup; Test(6); Test(7); Test(6); Test(7) END Warm;
PROCEDURE Reverse*; BEGIN Setup; Test(7); Test(6) END Reverse;
END NativeO7Lists.
