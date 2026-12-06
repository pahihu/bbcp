MODULE NativeEditorCompiler;
IMPORT NativeTestFonts, Dialog, StdDialog, StdWindows, Converters, TextModels, TextViews, Documents, Stores, DevCompiler, DevMarkers, Views, Kernel, Files, DevCompilerLog;
TYPE Reporter = POINTER TO RECORD (Dialog.ShowHook) END;
VAR status: ARRAY 1024 OF CHAR;
PROCEDURE (h: Reporter) ShowParamMsg(IN str,p0,p1,p2: ARRAY OF CHAR);
BEGIN END ShowParamMsg;
PROCEDURE (h: Reporter) ShowParamStatus(IN str,p0,p1,p2: ARRAY OF CHAR);
BEGIN status:=str$ END ShowParamStatus;
PROCEDURE Value(name: Kernel.Name): INTEGER;
 VAR m: Kernel.Module; p: Kernel.Command;
BEGIN
 m:=Kernel.ThisMod(name); ASSERT(m#NIL);
 p:=Kernel.ThisCommand(m,"Check"); ASSERT(p#NIL); p(); RETURN 1
END Value;
PROCEDURE Append(w: TextModels.Writer; IN s: ARRAY OF CHAR);
 VAR i: INTEGER;
BEGIN FOR i:=0 TO LEN(s$)-1 DO w.WriteChar(s[i]) END END Append;
PROCEDURE Run*;
 VAR t: TextModels.Model; r: TextModels.Reader; w: TextModels.Writer;
     reporter: Reporter; v: TextViews.View; marker: Views.View; mv: DevMarkers.View; store: Stores.Store; f: Files.File; err: BOOLEAN; pos,beg,end: INTEGER;
BEGIN
 StdWindows.Init; NEW(reporter); Dialog.SetShowHook(reporter);
 Converters.Register("StdDocuments.ImportDocument","StdDocuments.ExportDocument","","odc",{});
 t:=TextModels.dir.NewFromString("not source ");
 beg:=t.Length(); w:=t.NewWriter(NIL); w.SetPos(beg);
 Append(w,"MODULE DevEditorWitness; (* ");
 w.WriteChar(03A9X);
 v:=TextViews.dir.New(TextModels.dir.NewFromString("embedded"));
 w.WriteView(v,1000,1000);
 Append(w," *) PROCEDURE Check*; BEGIN ASSERT(6*7=42) END Check; END DevEditorWitness.");
 end:=t.Length(); Append(w," invalid trailing text");
 DevMarkers.Insert(t,0,DevMarkers.dir.New(0)); INC(beg); INC(end);
 DevCompiler.CompileRange(t,beg,end,err,pos);
 ASSERT(~err & (pos=-1)); ASSERT(Value("DevEditorWitness")=1);
 ASSERT(t.Length()>end);
 r:=t.NewReader(NIL); r.ReadView(marker); ASSERT(marker=v); r.ReadView(marker); ASSERT(r.eot);
 t:=TextModels.dir.NewFromString("prefix MODULE DevEditorBad; BEGIN noSuchVariable:=1 END DevEditorBad.");
 beg:=7;
 DevCompiler.CompileRange(t,beg,t.Length(),err,pos);
 DevCompilerLog.String("diagnostic model position "); DevCompilerLog.Int(pos); DevCompilerLog.Ln; ASSERT(err & (pos=48));
 f:=Files.dir.Old(Files.dir.This("Dev/Code"),"EditorBad.ocf",FALSE); ASSERT(f=NIL);
 r:=t.NewReader(NIL); r.ReadView(marker);
 ASSERT(~r.eot & (marker IS DevMarkers.View) & (r.Pos()=49));
 DevCompilerLog.String("marker found"); DevCompilerLog.Ln; mv:=marker(DevMarkers.View); ASSERT(mv.err=0);
 DevCompilerLog.String("loading resource"); DevCompilerLog.Ln; DevMarkers.LoadMsg(mv); DevCompilerLog.String("loaded resource"); DevCompilerLog.Ln; ASSERT(mv.msg#NIL); ASSERT(mv.msg^="undeclared identifier");
 DevCompilerLog.String("show first"); DevCompilerLog.Ln; DevMarkers.ShowFirstError(t,TextViews.focusOnly); ASSERT(status="undeclared identifier");
 DevCompiler.CompileRange(t,beg,t.Length(),err,pos);
 ASSERT(err & (pos=48));
 r:=t.NewReader(NIL); r.ReadView(marker); ASSERT(~r.eot & (r.Pos()=49));
 r.ReadView(marker); ASSERT(r.eot);
 DevMarkers.Unmark(t); r:=t.NewReader(NIL); r.ReadView(marker); ASSERT(r.eot);
 (* A stale marker before a selected range must not shift source boundaries. *)
 t:=TextModels.dir.NewFromString("prefix MODULE DevMarkerRecovery; PROCEDURE Check*; BEGIN ASSERT(TRUE) END Check; END DevMarkerRecovery.");
 DevMarkers.Insert(t,2,DevMarkers.dir.New(0));
 DevCompiler.CompileRange(t,8,t.Length(),err,pos); ASSERT(~err & (pos=-1));
 ASSERT(Value("DevMarkerRecovery")=1);

 t:=TextModels.dir.NewFromString("MODULE DevEditorRecovery; PROCEDURE Check*; BEGIN ASSERT(9=9) END Check; END DevEditorRecovery.");
 DevCompiler.CompileText(t,0,err); ASSERT(~err);
 ASSERT(Value("DevEditorRecovery")=1);
 (* Import a real ODC document, edit the live model, and compile it. *)
 DevCompilerLog.String("ODC import"); DevCompilerLog.Ln;
 t:=TextModels.dir.NewFromString("MODULE DevEditorODC; PROCEDURE Check*; BEGIN ASSERT(1=0) END Check; END DevEditorODC.");
 v:=TextViews.dir.New(t); f:=Files.dir.Temp(); Documents.ExportDocument(v,f);
 Documents.ImportDocument(f,store); ASSERT(store IS TextViews.View);
 DevCompilerLog.String("ODC imported"); DevCompilerLog.Ln;
 t:=store(TextViews.View).ThisModel(); w:=t.NewWriter(NIL);
 (* Replace the false assertion's right operand, without writing the ODC. *)
 beg:=0; r:=t.NewReader(NIL); r.SetPos(0); r.Read;
 WHILE ~r.eot & (r.char#"=") DO INC(beg); r.Read END;
 ASSERT(~r.eot); t.Delete(beg+1,beg+2); w.SetPos(beg+1); w.WriteChar("1");
 DevCompiler.CompileText(t,0,err); ASSERT(~err);
 ASSERT(Value("DevEditorODC")=1);
 f.Close;
 Kernel.Collect;
 DevCompilerLog.String("Native editor compiler: range, Unicode, embedded view, exact diagnostic, recovery, unsaved ODC edit and native execution OK");
 DevCompilerLog.Ln
END Run;
END NativeEditorCompiler.
