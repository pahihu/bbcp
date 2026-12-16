MODULE NativeOptions;
IMPORT NativeTestFonts, StdWindows, StdDialog, StdTextConv, Converters, Dialog,
       LinDialogLoc, TextModels, TextViews, Files, Documents, Kernel, DevCompiler,
       DevSelectors, Strings, DevCompilerLog, V:=DevCPVarm64;
TYPE Reporter = POINTER TO RECORD (Dialog.ShowHook) END;
PROCEDURE (h: Reporter) ShowParamMsg(IN str,p0,p1,p2: ARRAY OF CHAR);
BEGIN END ShowParamMsg;
PROCEDURE (h: Reporter) ShowParamStatus(IN str,p0,p1,p2: ARRAY OF CHAR);
BEGIN END ShowParamStatus;
PROCEDURE Exists(path,name: Files.Name): BOOLEAN;
 VAR f: Files.File;
BEGIN f:=Files.dir.Old(Files.dir.This(path),name,FALSE);
 IF f=NIL THEN RETURN FALSE END; f.Close; RETURN TRUE
END Exists;
PROCEDURE Execute(name: Kernel.Name);
 VAR m: Kernel.Module; cmd: Kernel.Command;
BEGIN m:=Kernel.ThisMod(name); ASSERT(m#NIL); cmd:=Kernel.ThisCommand(m,"Check"); ASSERT(cmd#NIL); cmd()
END Execute;
PROCEDURE Compile(IN source,flags: ARRAY OF CHAR; OUT error: BOOLEAN);
 VAR t: TextModels.Model; pos: INTEGER;
BEGIN
 t:=TextModels.dir.NewFromString(source);
 DevCompiler.CompileRangeOptions(t,0,t.Length(),flags,error,pos)
END Compile;
PROCEDURE Append(w: TextModels.Writer; IN str: ARRAY OF CHAR);
 VAR i: INTEGER;
BEGIN FOR i:=0 TO LEN(str$)-1 DO w.WriteChar(str[i]) END END Append;
PROCEDURE Run*;
 VAR t,list: TextModels.Model; w: TextModels.Writer; r: TextModels.Reader;
     f: Files.File; loc: Files.Locator; res,i,n,pos: INTEGER; error,hints: BOOLEAN;
     opt: SET; reporter: Reporter; out: ARRAY 4096 OF CHAR;
BEGIN
 StdWindows.Init; LinDialogLoc.Install; NEW(reporter); Dialog.SetShowHook(reporter);
 Converters.Register("StdDocuments.ImportDocument","StdDocuments.ExportDocument","","odc",{});
 StdTextConv.Install; DevCompiler.InitLogMarks;
 ASSERT(DevCompiler.ParseOptions("!?$",opt,hints) & hints);
 ASSERT(~DevCompiler.ParseOptions("!!",opt,hints));
 ASSERT(DevCompiler.ParseOptions("+",opt,hints) & (V.arithmeticChecks IN opt));
 ASSERT(DevCompiler.ParseOptions("",opt,hints) & ~(V.arithmeticChecks IN opt));
 ASSERT(~DevCompiler.ParseOptions("-",opt,hints));
 ASSERT(~DevCompiler.ParseOptions("@",opt,hints));
 (* ASSERT expression side effects are retained by default and omitted only by !.
    A separately evaluated ordinary IF and all explicit HALT instructions remain. *)
 Compile("MODULE DevAssertOn; VAR n: INTEGER; PROCEDURE Test(): BOOLEAN; BEGIN INC(n); RETURN TRUE END Test; PROCEDURE Check*; BEGIN ASSERT(Test()); IF n#1 THEN HALT(90) END END Check; END DevAssertOn.","",error); ASSERT(~error); Execute("DevAssertOn");
 Compile("MODULE DevAssertOff; VAR n: INTEGER; PROCEDURE Test(): BOOLEAN; BEGIN INC(n); RETURN TRUE END Test; PROCEDURE Check*; BEGIN ASSERT(Test()); IF n#0 THEN HALT(90) END END Check; END DevAssertOff.","!",error); ASSERT(~error); Execute("DevAssertOff");
 Compile("MODULE DevAssertAgain; VAR n: INTEGER; PROCEDURE Test(): BOOLEAN; BEGIN INC(n); RETURN TRUE END Test; PROCEDURE Check*; BEGIN ASSERT(Test()); IF n#1 THEN HALT(90) END END Check; END DevAssertAgain.","",error); ASSERT(~error); Execute("DevAssertAgain");
 Compile("MODULE DevSymbolOnly; CONST Value*=42; END DevSymbolOnly.","----",error);
 ASSERT(~error & Exists("Dev/Sym","SymbolOnly.osf") & ~Exists("Dev/Code","SymbolOnly.ocf"));
 Compile("MODULE DevOberonOption; TYPE R*=ABSTRACT RECORD END; END DevOberonOption.","$",error); ASSERT(error);
 Compile("MODULE DevOberonOption; TYPE R*=ABSTRACT RECORD END; END DevOberonOption.","",error); ASSERT(~error);
 (* Actual per-entry options, including full-list validation before side effects. *)
 t:=TextModels.dir.NewFromString("DevOptionList ! DevOptionSymbol ---- DevOptionAfter !!");
 DevCompiler.CompileList(t,0,t.Length(),error); ASSERT(error & ~Exists("Dev/Code","OptionList.ocf"));
 t:=TextModels.dir.NewFromString("DevOptionList ! DevOptionSymbol ----");
 DevCompiler.CompileList(t,0,t.Length(),error); ASSERT(~error); Execute("DevOptionList");
 ASSERT(Exists("Dev/Sym","OptionSymbol.osf") & ~Exists("Dev/Code","OptionSymbol.ocf"));
 (* Original selector views in a real ODC: choose 2, compile and execute. *)
 t:=TextModels.dir.New(); w:=t.NewWriter(NIL);
 Append(w,"MODULE DevOptionSelect; CONST Value* = ");
 w.WriteView(DevSelectors.dir.New(DevSelectors.left),1000,1000); Append(w,"Mode");
 w.WriteView(DevSelectors.dir.New(DevSelectors.middle),1000,1000); Append(w,"1");
 w.WriteView(DevSelectors.dir.New(DevSelectors.middle),1000,1000); Append(w,"2");
 w.WriteView(DevSelectors.dir.New(DevSelectors.right),1000,1000);
 Append(w,"; PROCEDURE Check*; BEGIN ASSERT(Value=2) END Check; END DevOptionSelect.");
 loc:=Files.dir.This("Dev/Mod"); f:=Files.dir.New(loc,FALSE); ASSERT(f#NIL);
 Documents.ExportDocument(TextViews.dir.New(t),f); f.Register("OptionSelect","odc",FALSE,res); ASSERT(res=0);
 t:=TextModels.dir.NewFromString('DevOptionSelect (Mode: "2")');
 DevCompiler.CompileList(t,0,t.Length(),error); ASSERT(~error); Execute("DevOptionSelect");
 (* Filename variants retain logical import dependencies. *)
 t:=TextModels.dir.NewFromString("Variant @arm64");
 DevCompiler.BuildList(t,0,t.Length(),list,error); ASSERT(~error & (list#NIL));
 r:=list.NewReader(NIL); r.SetPos(0); n:=list.Length(); ASSERT(n<LEN(out));
 FOR i:=0 TO n-1 DO r.ReadChar(out[i]) END; out[n]:=0X;
 Strings.Find(out,"VariantZBase__arm64",0,pos); ASSERT(pos=0);
 Strings.Find(out,"VariantAUse",0,pos); ASSERT(pos>0);
 DevCompiler.CompileList(list,0,list.Length(),error); ASSERT(~error); Execute("VariantAUse");
 t:=TextModels.dir.NewFromString("+ @arm64");
 DevCompiler.BuildList(t,0,t.Length(),list,error); ASSERT(~error & (list#NIL)); r:=list.NewReader(NIL); r.SetPos(0);
 n:=list.Length(); ASSERT(n<LEN(out)); FOR i:=0 TO n-1 DO r.ReadChar(out[i]) END; out[n]:=0X;
 Strings.Find(out,"VariantZBase__arm64",0,pos); ASSERT(pos>=0);
 Strings.Find(out,"DevOptionList",0,pos); ASSERT(pos<0);
 t:=TextModels.dir.NewFromString("* @arm64");
 DevCompiler.BuildList(t,0,t.Length(),list,error); ASSERT(~error & (list#NIL)); r:=list.NewReader(NIL); r.SetPos(0);
 n:=list.Length(); ASSERT(n<LEN(out)); FOR i:=0 TO n-1 DO r.ReadChar(out[i]) END; out[n]:=0X;
 Strings.Find(out,"DevOptionList",0,pos); ASSERT(pos>=0);
 Kernel.Collect; DevCompilerLog.String("Options: explicit assertion mode, default reset, symbol-only, Oberon mode, list flags, ODC selector, variants and wildcards OK"); DevCompilerLog.Ln
END Run;
END NativeOptions.
