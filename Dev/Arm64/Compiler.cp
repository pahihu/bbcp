MODULE DevCompiler;
(** Native ARM64 implementation of the original editor-facing commands.
    Keep the live TextModels document and the headless compiler independent. *)
IMPORT TextModels, TextViews, TextControllers, Dialog, Log, Kernel,
       Utf, Views, Files, Converters, Librarian, Strings, LinDialogPaths, TextMappers, DevCommanders, DevSelectors, DevMarkers, DevCPM, DevCPS, DevCPT, E:=DevCPEarm64, V:=DevCPVarm64;

TYPE Choice = POINTER TO RECORD title,entry: Files.Name; next: Choice END;
 NameNode = POINTER TO RECORD name: Files.Name; next: NameNode; pos: INTEGER;
  opt: SET; hints: BOOLEAN; choices: Choice
 END;
 BuildNode = POINTER TO RECORD name,stem,source: Files.Name; next: BuildNode; deps: NameNode; state: INTEGER; variant: BOOLEAN END;
VAR logMarks: BOOLEAN; failedAt: INTEGER;

(* Match the original editor's optional integer overflow and narrowing
   checks: '+' enables them. Other safety checks remain enabled. Partial
   '-' modes and general check-elision are not accepted; four '-' switches
   mean original symbol-only compilation. *)
PROCEDURE ParseOptions*(IN flags: ARRAY OF CHAR; OUT opt: SET; OUT hints: BOOLEAN): BOOLEAN;
 VAR i,minus: INTEGER;
BEGIN
 opt:=V.editorOptions; hints:=FALSE; minus:=0;
 FOR i:=0 TO LEN(flags$)-1 DO
  CASE flags[i] OF
  | "!": IF ~(V.assertions IN opt) THEN RETURN FALSE END; EXCL(opt,V.assertions)
  | "+": INCL(opt,V.arithmeticChecks)
  | "$": INCL(opt,V.oberonMode)
  | "?": hints:=TRUE
  | "-": INC(minus)
  ELSE RETURN FALSE
  END
 END;
 IF minus=4 THEN EXCL(opt,V.objectOutput)
 ELSIF minus#0 THEN RETURN FALSE END;
 RETURN TRUE
END ParseOptions;

(* Use the parser's declared module name and the original OCF writer's
   code/data byte counts, not the document title or source filename.
   Symbol-only and foreign interface compilations emit no object. *)
PROCEDURE LogCompilation(error: BOOLEAN; opt: SET);
 VAR label,name: Files.Name; res,csize,dsize: INTEGER;
BEGIN
 Dialog.MapString("#Dev:Compiling",label); Log.String(label);
 Utf.Utf8ToString(DevCPT.SelfName,name,res);
 IF (res=0)&(name#"") THEN
  Log.String(' "'); Log.String(name); Log.Char('"')
 END;
 IF ~error THEN
  csize:=0; dsize:=0;
  IF (V.objectOutput IN opt)&(DevCPT.libName="") THEN csize:=E.pc; dsize:=E.dsize END;
  Log.String("  "); Log.Int(csize); Log.String("  "); Log.Int(dsize)
 END;
 Log.Ln
END LogCompilation;

PROCEDURE Range(text: TextModels.Model; beg,end: INTEGER; opt: SET; hints: BOOLEAN; OUT error: BOOLEAN; OUT pos: INTEGER);
 VAR source: POINTER TO ARRAY OF CHAR; r: TextModels.Reader;
     i,j,n,number,offset,first,last,oldBeg,oldEnd: INTEGER;
     view: Views.View; offsets: ARRAY 64 OF INTEGER;
BEGIN
 ASSERT(text#NIL,20); ASSERT((beg>=0)&(beg<=end)&(end<=text.Length()),21);
 error:=TRUE; pos:=-1;
 (* Remove only compiler markers, translating the original range boundaries. *)
 first:=beg; last:=end; oldBeg:=beg; oldEnd:=end;
 r:=text.NewReader(NIL); r.ReadView(view);
 WHILE ~r.eot DO
  IF view IS DevMarkers.View THEN
   i:=r.Pos()-1;
   IF i<oldBeg THEN DEC(first) END;
   IF i<oldEnd THEN DEC(last) END
  END;
  r.ReadView(view)
 END;
 DevMarkers.Unmark(text);
 n:=last-first;
 IF n>=1000000H THEN Log.String("ARM64 compiler: source too long"); Log.Ln; RETURN END;
 NEW(source,n+1); r:=text.NewReader(NIL); r.SetPos(first);
 FOR i:=0 TO n-1 DO
  r.Read; ASSERT(~r.eot);
  (* An embedded view consumes one model position. It is not CP source. *)
  IF r.view#NIL THEN source[i]:=" " ELSE source[i]:=r.char END
 END;
 source[n]:=0X;
 DevCPT.SelfName:=""; (* a malformed header must not reuse the previous name *)
 error:=~V.CompileTextOptions(source^,n,opt);
 LogCompilation(error,opt);
 i:=0;
 WHILE (error OR hints) & DevCPM.Diagnostic(i,number,offset) DO
  offset:=first+MAX(0,MIN(n,offset));
  IF (pos<0) OR (offset<pos) THEN pos:=offset END;
  (* Earlier insertions shift subsequent model positions, not parser offsets. *)
  ASSERT(i<LEN(offsets));
  offsets[i]:=offset;
  FOR j:=0 TO i-1 DO
   IF offsets[j]<=offsets[i] THEN INC(offset) END
  END;
  DevMarkers.Insert(text,offset,DevMarkers.dir.New(number));

  Log.String("Compiler diagnostic "); Log.Int(number);
  Log.String(" at "); Log.Int(offsets[i]); Log.Ln; INC(i)
 END;
 IF error THEN Log.String("ARM64 compilation failed"); Log.Ln END
END Range;

PROCEDURE CompileRange*(text: TextModels.Model; beg,end: INTEGER; OUT error: BOOLEAN; OUT pos: INTEGER);
BEGIN Range(text,beg,end,V.editorOptions,FALSE,error,pos) END CompileRange;

PROCEDURE CompileRangeOptions*(text: TextModels.Model; beg,end: INTEGER; IN flags: ARRAY OF CHAR; OUT error: BOOLEAN; OUT pos: INTEGER);
 VAR opt: SET; hints: BOOLEAN;
BEGIN
 IF ParseOptions(flags,opt,hints) THEN Range(text,beg,end,opt,hints,error,pos)
 ELSE error:=TRUE; pos:=-1; Dialog.ShowMsg("Unsupported ARM64 compiler option")
 END
END CompileRangeOptions;

PROCEDURE CompileText* (text: TextModels.Model; beg: INTEGER; OUT error: BOOLEAN);
 VAR pos: INTEGER;
BEGIN
 ASSERT(text#NIL,20);
 CompileRange(text,beg,text.Length(),error,pos);
 IF error THEN DevMarkers.ShowFirstError(text,TextViews.focusOnly) END
END CompileText;

PROCEDURE Compile*;
 VAR text: TextModels.Model; error: BOOLEAN;
BEGIN
 text:=TextViews.FocusText();
 IF text=NIL THEN Dialog.ShowMsg("#Dev:NoTextViewFound")
 ELSE Dialog.ShowStatus("#Dev:Compiling"); CompileText(text,0,error);
  IF ~error THEN Dialog.ShowStatus("#Dev:Ok") END
 END
END Compile;

PROCEDURE CompileSelection*;
 VAR c: TextControllers.Controller; beg,end,pos: INTEGER; error: BOOLEAN;
BEGIN
 c:=TextControllers.Focus();
 IF c=NIL THEN Dialog.ShowMsg("#Dev:NoTextViewFound")
 ELSIF ~c.HasSelection() THEN Dialog.ShowMsg("#Dev:NoSelectionFound")
 ELSE c.GetSelection(beg,end); CompileRange(c.text,beg,end,error,pos);
  IF error THEN DevMarkers.ShowFirstError(c.text,TextViews.focusOnly) END
 END
END CompileSelection;

PROCEDURE CompileOpt* (opt: ARRAY OF CHAR);
 VAR text: TextModels.Model; error: BOOLEAN; pos: INTEGER;
BEGIN
 text:=TextViews.FocusText();
 IF text=NIL THEN Dialog.ShowMsg("#Dev:NoTextViewFound")
 ELSE
  Dialog.ShowStatus("#Dev:Compiling");
  CompileRangeOptions(text,0,text.Length(),opt,error,pos);
  IF error THEN DevMarkers.ShowFirstError(text,TextViews.focusOnly)
  ELSE Dialog.ShowStatus("#Dev:Ok") END
 END
END CompileOpt;

PROCEDURE CompileAndUnload*;
 VAR text: TextModels.Model; error: BOOLEAN; name: Kernel.Name;
     res: INTEGER; m: Kernel.Module;
BEGIN
 text:=TextViews.FocusText();
 IF text=NIL THEN Dialog.ShowMsg("#Dev:NoTextViewFound"); RETURN END;
 CompileText(text,0,error);
 IF ~error THEN
  Utf.Utf8ToString(DevCPT.SelfName,name,res);
  IF res=0 THEN
   m:=Kernel.ThisLoadedMod(name);
   IF m#NIL THEN
    Kernel.UnloadMod(m);
    IF m.refcnt<0 THEN Log.String("Module unloaded")
    ELSE Log.String("Module remains referenced") END;
    Log.Ln
   END
  END
 END
END CompileAndUnload;

(* Original named-source lookup uses Librarian and the view hook so that
   a currently open document takes precedence over the saved file. *)
PROCEDURE GetSource(IN mod: ARRAY OF CHAR; OUT v: Views.View;
 OUT loc: Files.Locator; OUT name: Files.Name; OUT conv: Converters.Converter);
BEGIN
 v:=NIL; conv:=NIL;
 Librarian.lib.GetSpec(mod,"Mod",loc,name);
 IF (loc#NIL)&(loc.res=0) THEN
  LinDialogPaths.FindConverter(name,conv); v:=Views.Old(Views.dontAsk,loc,name,conv)
 END
END GetSource;

PROCEDURE LogMarks*(t: TextModels.Model; loc: Files.Locator; name: Files.Name);
 VAR r: TextModels.Reader; v: DevMarkers.View; line,col: INTEGER; path: Files.Name; num: ARRAY 16 OF CHAR;
BEGIN
 Dialog.GetLocPath(loc,path);
 r:=t.NewReader(NIL); r.SetPos(0); line:=1; col:=1; r.Read;
 WHILE ~r.eot DO
  IF (r.view#NIL) & (r.view IS DevMarkers.View) THEN
   v:=r.view(DevMarkers.View);
   IF v.msg=NIL THEN DevMarkers.LoadMsg(v) END;
   Log.String(path); Log.String("/"); Log.String(name); Log.String(":");
   Strings.IntToString(line,num); Log.String(num); Log.String(":");
   Strings.IntToString(col,num); Log.String(num); Log.String(": error: ");
   IF v.msg#NIL THEN Log.String(v.msg^) ELSE Log.Int(v.err) END; Log.Ln
  ELSIF r.char=TextModels.line THEN INC(line); col:=1
  ELSE INC(col)
  END;
  r.Read
 END
END LogMarks;

PROCEDURE ValidName(IN name: ARRAY OF CHAR): BOOLEAN;
 VAR i: INTEGER;
BEGIN
 IF (LEN(name$)=0) OR (LEN(name$)>=LEN(Kernel.Name)) THEN RETURN FALSE END;
 IF ~Strings.IsIdentStart(name[0]) THEN RETURN FALSE END;
 i:=1; WHILE Strings.IsIdent(name[i]) DO INC(i) END;
 RETURN name[i]=0X
END ValidName;

PROCEDURE Named(IN mod: ARRAY OF CHAR; opt: SET; hints: BOOLEAN; choices: Choice; OUT error: BOOLEAN);
 VAR v: Views.View; loc: Files.Locator; name: Files.Name;
     conv: Converters.Converter; t: TextModels.Model; pos: INTEGER;
BEGIN
 error:=TRUE;
 IF ~ValidName(mod) THEN Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
 GetSource(mod,v,loc,name,conv);
 IF (loc=NIL) OR (loc.res#0) OR (v=NIL) THEN
  Dialog.ShowParamMsg("#Dev:CannotOpenFile",mod,"",""); RETURN
 END;
 IF ~(v IS TextViews.View) THEN
  Dialog.ShowParamMsg("#Dev:NoTextFileFound",name,"",""); RETURN
 END;
 t:=v(TextViews.View).ThisModel();
 WHILE choices#NIL DO DevSelectors.ChangeTo(t,choices.title,choices.entry); choices:=choices.next END;
 Range(t,0,t.Length(),opt,hints,error,pos);
 IF error THEN
  IF logMarks THEN LogMarks(t,loc,name)
  ELSE Views.Open(v,loc,name,conv); DevMarkers.ShowFirstError(t,TextViews.any)
  END
 END
END Named;

PROCEDURE CompileNamed*(IN mod: ARRAY OF CHAR; OUT error: BOOLEAN);
BEGIN Named(mod,V.editorOptions,FALSE,NIL,error) END CompileNamed;

(* Validate the entire bounded list, including flags and selectors, before compiling. *)
PROCEDURE CompileList*(text: TextModels.Model; beg,end: INTEGER; OUT error: BOOLEAN);
 VAR copy: TextModels.Model; r: TextModels.Reader; w: TextModels.Writer;
     s: TextMappers.Scanner; i,k: INTEGER; first,last,node: NameNode;
     flags: ARRAY 64 OF CHAR; choice,tail: Choice;
BEGIN
 ASSERT(text#NIL); ASSERT((beg>=0)&(beg<=end)&(end<=text.Length()));
 error:=TRUE; failedAt:=beg; copy:=TextModels.dir.New(); w:=copy.NewWriter(NIL);
 r:=text.NewReader(NIL); r.SetPos(beg);
 FOR i:=beg TO end-1 DO
  r.Read; IF r.view#NIL THEN Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
  w.WriteChar(r.char)
 END;
 s.ConnectTo(copy); s.Scan; first:=NIL; last:=NIL;
 WHILE s.type#TextMappers.eot DO
  IF (s.type#TextMappers.string) OR ~ValidName(s.string) THEN
   Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN
  END;
  NEW(node); node.name:=s.string$; node.pos:=beg+s.start;
  IF first=NIL THEN first:=node ELSE last.next:=node END;
  last:=node; s.Scan; k:=0; tail:=NIL;
  WHILE s.type=TextMappers.char DO
   IF s.char="(" THEN
    s.Scan;
    LOOP
     IF (s.type#TextMappers.string) OR (s.len>=LEN(Files.Name)) THEN Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
     NEW(choice); choice.title:=s.string$; s.Scan;
     IF (s.type#TextMappers.char) OR (s.char#":") THEN Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
     s.Scan;
     IF (s.type#TextMappers.string) OR (s.len>=LEN(Files.Name)) THEN Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
     choice.entry:=s.string$;
     IF tail=NIL THEN node.choices:=choice ELSE tail.next:=choice END; tail:=choice;
     s.Scan;
     IF (s.type=TextMappers.char)&(s.char=")") THEN s.Scan; EXIT END;
     IF (s.type#TextMappers.char) OR (s.char#",") THEN Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
     s.Scan
    END
   ELSE
    IF k>=LEN(flags)-1 THEN Dialog.ShowMsg("Unsupported ARM64 compiler option"); RETURN END;
    flags[k]:=s.char; INC(k); s.Scan
   END
  END;
  flags[k]:=0X;
  IF ~ParseOptions(flags,node.opt,node.hints) THEN Dialog.ShowMsg("Unsupported ARM64 compiler option"); RETURN END
 END;
 IF first=NIL THEN Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
 error:=FALSE; node:=first;
 WHILE (node#NIL)&~error DO failedAt:=node.pos; Named(node.name,node.opt,node.hints,node.choices,error); node:=node.next END
END CompileList;

PROCEDURE CompileModuleList*;
 VAR c: TextControllers.Controller; beg,end: INTEGER; error: BOOLEAN;
BEGIN
 c:=TextControllers.Focus();
 IF c=NIL THEN Dialog.ShowMsg("#Dev:NoTextViewFound")
 ELSE
  IF c.HasSelection() THEN c.GetSelection(beg,end) ELSE beg:=0; end:=c.text.Length() END;
  Dialog.ShowStatus("#Dev:Compiling"); CompileList(c.text,beg,end,error);
  IF ~error THEN Dialog.ShowStatus("#Dev:Ok")
  ELSIF c.HasSelection() & (failedAt<end) THEN c.SetSelection(failedAt,end) END
 END
END CompileModuleList;

PROCEDURE CompileThis*;
 VAR p: DevCommanders.Par; error: BOOLEAN;
BEGIN
 p:=DevCommanders.par; DevCommanders.par:=NIL;
 IF p=NIL THEN Dialog.ShowMsg("#Dev:NoTextViewFound")
 ELSE
  Dialog.ShowStatus("#Dev:Compiling"); CompileList(p.text,p.beg,p.end,error);
  IF ~error THEN Dialog.ShowStatus("#Dev:Ok") END
 END
END CompileThis;

PROCEDURE InitLogMarks*;
BEGIN logMarks:=TRUE END InitLogMarks;

(* Discover headers with the same native compiler scanner, not a second
   language parser. No recursive invocation of the global scanner. *)
PROCEDURE Header(node: BuildNode; OUT error: BOOLEAN);
 VAR v: Views.View; loc: Files.Locator; name,decl,dep: Files.Name;
     conv: Converters.Converter; t: TextModels.Model; r: TextModels.Reader;
     source: POINTER TO ARRAY OF CHAR; i,n,res: INTEGER; sym: BYTE;
     item: NameNode;
BEGIN
 error:=TRUE; GetSource(node.source,v,loc,name,conv);
 IF (v=NIL) OR ~(v IS TextViews.View) THEN RETURN END;
 t:=v(TextViews.View).ThisModel(); n:=t.Length();
 IF n>=1000000H THEN RETURN END;
 NEW(source,n+1); r:=t.NewReader(NIL); r.SetPos(0);
 FOR i:=0 TO n-1 DO
  r.Read; IF r.view#NIL THEN source[i]:=" " ELSE source[i]:=r.char END
 END;
 source[n]:=0X; DevCPM.InitText(source^,n); DevCPS.Init;
 DevCPS.Get(sym);
 IF sym=DevCPS.module THEN
  DevCPS.Get(sym);
  IF sym=DevCPS.ident THEN
   Utf.Utf8ToString(DevCPS.name,decl,res);
   IF res=0 THEN
    node.name:=decl$;
    DevCPS.Get(sym);
    IF sym=DevCPS.lbrak THEN
     REPEAT DevCPS.Get(sym) UNTIL (sym=DevCPS.rbrak) OR (sym=DevCPS.eof);
     IF sym=DevCPS.rbrak THEN DevCPS.Get(sym) END
    END;
    IF sym=DevCPS.semicolon THEN
     DevCPS.Get(sym); error:=FALSE;
     IF sym=DevCPS.import THEN
      DevCPS.Get(sym);
      LOOP
       IF sym#DevCPS.ident THEN error:=TRUE; EXIT END;
       Utf.Utf8ToString(DevCPS.name,dep,res);
       IF res#0 THEN error:=TRUE; EXIT END;
       DevCPS.Get(sym);
       IF sym=DevCPS.becomes THEN
        DevCPS.Get(sym);
        IF sym#DevCPS.ident THEN error:=TRUE; EXIT END;
        Utf.Utf8ToString(DevCPS.name,dep,res);
        IF res#0 THEN error:=TRUE; EXIT END;
        DevCPS.Get(sym)
       END;
       IF (dep#"SYSTEM")&(dep#"COM") THEN
        NEW(item); item.name:=dep$; item.next:=node.deps; node.deps:=item
       END;
       IF sym=DevCPS.semicolon THEN EXIT
       ELSIF sym=DevCPS.comma THEN DevCPS.Get(sym)
       ELSE error:=TRUE; EXIT END
      END
     END
    END
   END
  END
 END;
 error:=error OR ~DevCPM.noerr;
 DevCPM.Close
END Header;

(* The stem is only for selecting filename variants before reading headers. *)
PROCEDURE FindStem(list: BuildNode; IN name: ARRAY OF CHAR): BuildNode;
BEGIN
 WHILE (list#NIL)&(list.stem#name) DO list:=list.next END;
 RETURN list
END FindStem;

(* Imports refer to declared names. Prefer the normal source (including its
   selected platform variant) over alternate filenames declaring the same
   module. A lone alternate is a valid provider too. *)
PROCEDURE Provider(list: BuildNode; IN name: ARRAY OF CHAR): BuildNode;
 VAR candidate: BuildNode;
BEGIN
 candidate:=NIL;
 WHILE list#NIL DO
  IF list.name=name THEN
   IF list.stem=name THEN RETURN list END;
   IF candidate=NIL THEN candidate:=list END
  END;
  list:=list.next
 END;
 RETURN candidate
END Provider;

PROCEDURE Contains(list: NameNode; IN name: ARRAY OF CHAR): BOOLEAN;
BEGIN
 WHILE (list#NIL)&(list.name#name) DO list:=list.next END; RETURN list#NIL
END Contains;

PROCEDURE Visit(node,all: BuildNode; subs: NameNode; w: TextModels.Writer; VAR error: BOOLEAN);
 VAR dep: NameNode; next: BuildNode; i: INTEGER; head,tail: Files.Name;
BEGIN
 IF node.state=1 THEN
  error:=TRUE; Dialog.ShowParamMsg("Cyclic import: ^0",node.name,"","");
  Log.String("Cyclic import: "); Log.String(node.name); Log.Ln; RETURN
 ELSIF node.state=2 THEN RETURN END;
 node.state:=1;
 (* Include every selected physical source, but leave the preferred provider
    last, so importers see the same interface as the final object on disk. *)
 IF Provider(all,node.name)=node THEN
  next:=all;
  WHILE (next#NIL)&~error DO
   IF (next#node)&(next.name=node.name) THEN Visit(next,all,subs,w,error) END;
   next:=next.next
  END
 END;
 dep:=node.deps;
 WHILE (dep#NIL)&~error DO
  next:=Provider(all,dep.name);
  IF next#NIL THEN Visit(next,all,subs,w,error)
  ELSE
   Librarian.lib.SplitName(dep.name,head,tail);
   IF Contains(subs,head) THEN
    error:=TRUE; Dialog.ShowParamMsg("#Dev:SourcefileNotFound",dep.name,"","")
   END
  END;
  dep:=dep.next
 END;
 IF ~error THEN
  node.state:=2;
  FOR i:=0 TO LEN(node.source$)-1 DO w.WriteChar(node.source[i]) END;
  w.WriteChar(TextModels.line)
 END
END Visit;

PROCEDURE AddSub(VAR subs: NameNode; IN name: ARRAY OF CHAR);
 VAR node,last: NameNode;
BEGIN
 IF Contains(subs,name) THEN RETURN END;
 NEW(node); node.name:=name$;
 IF subs=NIL THEN subs:=node
 ELSE last:=subs; WHILE last.next#NIL DO last:=last.next END; last.next:=node
 END
END AddSub;

PROCEDURE Wildcard(VAR subs: NameNode; userOnly: BOOLEAN);
 CONST excluded=":Code:Docu:Sym:";
       base=":Com:Comm:Ctl:Dev:Form:Host:Obx:Ole:Sql:Std:System:Text:Win:Xhtml:";
 VAR dirs: Files.LocInfo; loc: Files.Locator; info: Files.LocInfo; key: Files.Name;
     i,n,pos: INTEGER;
BEGIN
 dirs:=Files.dir.LocList(Files.dir.This(""));
 WHILE dirs#NIL DO
  IF ValidName(dirs.name) THEN
   n:=LEN(dirs.name$);
   key[0]:=":";
   FOR i:=0 TO n-1 DO key[i+1]:=dirs.name[i] END;
   key[n+1]:=":"; key[n+2]:=0X;
   Strings.Find(excluded,key,0,pos);
   IF (pos<0)&userOnly THEN Strings.Find(base,key,0,pos) END;
   IF pos<0 THEN
    loc:=Files.dir.This(dirs.name); info:=Files.dir.LocList(loc);
    WHILE (info#NIL)&(info.name#"Mod") DO info:=info.next END;
    IF info#NIL THEN AddSub(subs,dirs.name) END
   END
  END;
  dirs:=dirs.next
 END
END Wildcard;

(* @variant chooses physical __variant sources for a logical module.
   A matching specific source overrides an unsuffixed fallback. *)
PROCEDURE BuildList*(text: TextModels.Model; beg,end: INTEGER;
 OUT result: TextModels.Model; OUT error: BOOLEAN);
 VAR copy: TextModels.Model; r: TextModels.Reader; w: TextModels.Writer;
     s: TextMappers.Scanner; loc: Files.Locator; fi: Files.FileInfo;
     sub,mod,physical,filter: Files.Name; i,n,j,k,at: INTEGER;
     all,last,node: BuildNode; subs,entry: NameNode; variant,selected: BOOLEAN;
BEGIN
 ASSERT(text#NIL); ASSERT((beg>=0)&(beg<=end)&(end<=text.Length()));
 result:=NIL; error:=TRUE; copy:=TextModels.dir.New(); w:=copy.NewWriter(NIL);
 r:=text.NewReader(NIL); r.SetPos(beg);
 FOR i:=beg TO end-1 DO
  r.Read; IF r.view#NIL THEN RETURN END; w.WriteChar(r.char)
 END;
 s.ConnectTo(copy); s.Scan; all:=NIL; last:=NIL; subs:=NIL; filter:="";
 WHILE s.type#TextMappers.eot DO
  IF (s.type=TextMappers.string)&ValidName(s.string) THEN AddSub(subs,s.string)
  ELSIF (s.type=TextMappers.char)&((s.char="+") OR (s.char="*")) THEN Wildcard(subs,s.char="+")
  ELSIF (s.type=TextMappers.char)&(s.char="@")&(filter="") THEN
   s.Scan;
   IF (s.type#TextMappers.string) OR ~ValidName(s.string) THEN Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
   filter:=s.string$
  ELSE Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
  s.Scan
 END;
 entry:=subs;
 WHILE entry#NIL DO
  sub:=entry.name$; loc:=Files.dir.This(sub); loc:=loc.This("Mod"); fi:=Files.dir.FileList(loc);
  IF loc.res#0 THEN Dialog.ShowParamMsg("#Dev:SourcefileNotFound",sub,"",""); RETURN END;
  WHILE fi#NIL DO
   IF (fi.type=Files.docType) OR (fi.type="cp") THEN
    n:=LEN(fi.name$)-LEN(fi.type$)-1;
    IF sub="System" THEN j:=0 ELSE j:=LEN(sub$) END;
    IF (n>0)&(j+n<LEN(mod)) THEN
     physical:=sub$; FOR i:=0 TO n-1 DO physical[j+i]:=fi.name[i] END; physical[j+n]:=0X;
     Strings.Find(physical,"__",j,at); variant:=at>=0; selected:=~variant;
     IF variant THEN
      IF filter#"" THEN Strings.Find(physical,filter,at+2,k); selected:=k=at+2 END
     END;
     IF selected & ValidName(physical) THEN
      mod:=physical$; IF variant THEN mod[at]:=0X END;
      IF ValidName(mod) THEN
       node:=FindStem(all,mod);
       IF node=NIL THEN
        NEW(node); node.stem:=mod$; node.source:=physical$; node.variant:=variant;
        IF all=NIL THEN all:=node ELSE last.next:=node END; last:=node
       ELSIF variant & ~node.variant THEN node.source:=physical$; node.variant:=TRUE
       ELSIF variant & node.variant & (node.source#physical) THEN
        Dialog.ShowParamMsg("Ambiguous source variant: ^0",mod,"",""); RETURN
       END
      END
     END
    END
   END;
   fi:=fi.next
  END;
  entry:=entry.next
 END;
 IF all=NIL THEN Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
 node:=all; error:=FALSE;
 WHILE (node#NIL)&~error DO
  Header(node,error);
  IF error THEN Dialog.ShowParamMsg("#Dev:CannotOpenFile",node.source,"","") END;
  node:=node.next
 END;
 IF error THEN RETURN END;
 node:=all;
 WHILE node#NIL DO
  IF node.stem#node.name THEN
   last:=Provider(all,node.name);
   IF (last#node)&(last.stem#last.name) THEN
    error:=TRUE; Dialog.ShowParamMsg("Ambiguous module sources: ^0",node.name,"","");
    RETURN
   END
  END;
  node:=node.next
 END;
 copy:=TextModels.dir.New(); w:=copy.NewWriter(NIL); node:=all;
 WHILE (node#NIL)&~error DO Visit(node,all,subs,w,error); node:=node.next END;
 IF ~error THEN result:=copy END
END BuildList;

PROCEDURE SubsystemList(OUT result: TextModels.Model; OUT error: BOOLEAN);
 VAR p: DevCommanders.Par;
BEGIN
 p:=DevCommanders.par; DevCommanders.par:=NIL; result:=NIL; error:=TRUE;
 IF p=NIL THEN Dialog.ShowMsg("#Dev:NoTextViewFound")
 ELSE BuildList(p.text,p.beg,p.end,result,error)
 END
END SubsystemList;

PROCEDURE MakeList*;
 VAR list: TextModels.Model; error: BOOLEAN; title: Views.Title;
BEGIN
 SubsystemList(list,error);
 IF ~error THEN Dialog.MapString("#Dev:MakeList",title); Views.OpenAux(TextViews.dir.New(list),title) END
END MakeList;

PROCEDURE CompileSubs*;
 VAR list: TextModels.Model; error: BOOLEAN;
BEGIN
 SubsystemList(list,error);
 IF ~error THEN
  Dialog.ShowStatus("#Dev:Compiling"); CompileList(list,0,list.Length(),error);
  IF ~error THEN Dialog.ShowStatus("#Dev:Ok") END
 END
END CompileSubs;

END DevCompiler.
