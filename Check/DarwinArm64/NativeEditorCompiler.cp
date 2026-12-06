MODULE NativeEditorCompiler;
IMPORT NativeTestFonts, TextModels, TextViews, Documents, Stores, DevCompiler, Kernel, Files, DevCompilerLog;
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
     v: TextViews.View; store: Stores.Store; f: Files.File; err: BOOLEAN; pos,beg,end: INTEGER;
BEGIN
 t:=TextModels.dir.NewFromString("not source ");
 beg:=t.Length(); w:=t.NewWriter(NIL); w.SetPos(beg);
 Append(w,"MODULE DevEditorWitness; (* ");
 w.WriteChar(03A9X);
 v:=TextViews.dir.New(TextModels.dir.NewFromString("embedded"));
 w.WriteView(v,1000,1000);
 Append(w," *) PROCEDURE Check*; BEGIN ASSERT(6*7=42) END Check; END DevEditorWitness.");
 end:=t.Length(); Append(w," invalid trailing text");
 DevCompiler.CompileRange(t,beg,end,err,pos);
 ASSERT(~err & (pos=-1)); ASSERT(Value("DevEditorWitness")=1);
 ASSERT(t.Length()>end);
 t:=TextModels.dir.NewFromString("prefix MODULE DevEditorBad; BEGIN noSuchVariable:=1 END DevEditorBad.");
 beg:=7;
 DevCompiler.CompileRange(t,beg,t.Length(),err,pos);
 DevCompilerLog.String("diagnostic model position "); DevCompilerLog.Int(pos); DevCompilerLog.Ln; ASSERT(err & (pos=48));
 f:=Files.dir.Old(Files.dir.This("Dev/Code"),"EditorBad.ocf",FALSE); ASSERT(f=NIL);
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
