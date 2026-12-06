MODULE NativeModuleList;
IMPORT NativeTestFonts, StdDialog, StdWindows, StdLog, Strings, StdTextConv, Converters, Dialog,
       LinDialogLoc, TextModels, TextViews, Documents, Files, Kernel, DevCompiler,
       DevCommanders, DevCompilerLog;
TYPE Reporter = POINTER TO RECORD (Dialog.ShowHook) END;
VAR messages: INTEGER; status: ARRAY 256 OF CHAR;
PROCEDURE (h: Reporter) ShowParamMsg(IN str,p0,p1,p2: ARRAY OF CHAR);
BEGIN INC(messages) END ShowParamMsg;
PROCEDURE (h: Reporter) ShowParamStatus(IN str,p0,p1,p2: ARRAY OF CHAR);
BEGIN status:=str$ END ShowParamStatus;
PROCEDURE Exists(name: Files.Name): BOOLEAN;
 VAR f: Files.File;
BEGIN
 f:=Files.dir.Old(Files.dir.This("Dev/Code"),name,FALSE);
 IF f=NIL THEN RETURN FALSE END; f.Close; RETURN TRUE
END Exists;
PROCEDURE Run*;
 VAR t,list: TextModels.Model; p: DevCommanders.Par; r: Reporter;
     f: Files.File; loc: Files.Locator; res: INTEGER; error: BOOLEAN;
     m: Kernel.Module; cmd: Kernel.Command; reader: TextModels.Reader;
     logged: ARRAY 4096 OF CHAR; i,n: INTEGER;
BEGIN
 StdWindows.Init; LinDialogLoc.Install; NEW(r); Dialog.SetShowHook(r);
 Converters.Register("StdDocuments.ImportDocument","StdDocuments.ExportDocument","","odc",{});
 StdTextConv.Install;
 loc:=Files.dir.This("Dev/Mod");
 t:=TextModels.dir.NewFromString("MODULE DevBatchB; IMPORT DevBatchA; PROCEDURE Check*; BEGIN ASSERT(DevBatchA.Value()=42) END Check; END DevBatchB.");
 f:=Files.dir.New(loc,FALSE); ASSERT(f#NIL);
 Documents.ExportDocument(TextViews.dir.New(t),f);
 f.Register("BatchB","odc",FALSE,res); ASSERT(res=0);
 (* Validate whole list before compiling a valid first entry. *)
 t:=TextModels.dir.NewFromString("DevBatchA !!");
 DevCompiler.CompileList(t,0,t.Length(),error); ASSERT(error & ~Exists("BatchA.ocf"));
 (* Bounded selection ignores source outside it. *)
 t:=TextModels.dir.NewFromString("xxx DevBatchA DevBatchB !");
 DevCompiler.CompileList(t,4,t.Length()-2,error); ASSERT(~error);
 ASSERT(Exists("BatchA.ocf") & Exists("BatchB.ocf"));
 m:=Kernel.ThisMod("DevBatchB"); ASSERT(m#NIL);
 cmd:=Kernel.ThisCommand(m,"Check"); ASSERT(cmd#NIL); cmd();
 (* A real commander parameter is consumed exactly once. *)
 NEW(p); p.text:=TextModels.dir.NewFromString("DevBatchC"); p.beg:=0; p.end:=p.text.Length();
 DevCommanders.par:=p; DevCompiler.CompileThis;
 ASSERT((DevCommanders.par=NIL)&(status="#Dev:Ok")&Exists("BatchC.ocf"));
 DevCompiler.InitLogMarks;
 t:=TextModels.dir.NewFromString("DevBatchBad DevBatchAfter");
 DevCompiler.CompileList(t,0,t.Length(),error);
 ASSERT(error & ~Exists("BatchBad.ocf") & ~Exists("BatchAfter.ocf"));
 reader:=StdLog.text.NewReader(NIL); reader.SetPos(0);
 n:=MIN(StdLog.text.Length(),LEN(logged)-1);
 FOR i:=0 TO n-1 DO reader.ReadChar(logged[i]) END; logged[n]:=0X;
 Strings.Find(logged,"BatchBad.cp:2:",0,i); ASSERT(i>=0);
 Strings.Find(logged,"undeclared identifier",0,i); ASSERT(i>=0);
 DevCompiler.CompileNamed("DevNoSuchSource",error); ASSERT(error);
 ASSERT(messages>=2);
 t:=TextModels.dir.NewFromString("Build");
 DevCompiler.BuildList(t,0,t.Length(),list,error); ASSERT(~error & (list#NIL));
 reader:=list.NewReader(NIL); reader.SetPos(0); n:=list.Length();
 ASSERT(n<LEN(logged)); FOR i:=0 TO n-1 DO reader.ReadChar(logged[i]) END; logged[n]:=0X;
 Strings.Find(logged,"BuildZBase",0,i); ASSERT(i=0);
 Strings.Find(logged,"BuildAUse",0,i); ASSERT(i>0);
 NEW(p); p.text:=t; p.beg:=0; p.end:=t.Length();
 DevCommanders.par:=p; DevCompiler.CompileSubs; ASSERT((DevCommanders.par=NIL)&(status="#Dev:Ok"));
 m:=Kernel.ThisMod("BuildAUse"); ASSERT(m#NIL); cmd:=Kernel.ThisCommand(m,"Check"); ASSERT(cmd#NIL); cmd();
 t:=TextModels.dir.NewFromString("Cycle"); DevCompiler.BuildList(t,0,t.Length(),list,error); ASSERT(error & (list=NIL));
 t:=TextModels.dir.NewFromString("Bad"); DevCompiler.BuildList(t,0,t.Length(),list,error); ASSERT(error & (list=NIL));
 t:=TextModels.dir.NewFromString("Missing"); DevCompiler.BuildList(t,0,t.Length(),list,error); ASSERT(error & (list=NIL));
 DevCompilerLog.String("Subsystem list: dependency ordering, alias imports, execution, cycle and malformed header rejection OK"); DevCompilerLog.Ln;
 Kernel.Collect;
 DevCompilerLog.String("Module list: CP/ODC, ordered imports, bounded selection, commander parameter, validation and stop on error OK"); DevCompilerLog.Ln
END Run;
END NativeModuleList.
