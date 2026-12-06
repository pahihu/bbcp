MODULE DevCompiler;
(** Native ARM64 implementation of the original editor-facing commands.
    Keep the live TextModels document and the headless compiler independent. *)
IMPORT TextModels, TextViews, TextControllers, Dialog, Log, Kernel,
       Utf, Views, Files, Converters, Librarian, Strings, LinDialogPaths, TextMappers, DevCommanders, DevMarkers, DevCPM, DevCPS, DevCPT, V:=DevCPVarm64;

TYPE NameNode = POINTER TO RECORD name: Files.Name; next: NameNode; pos: INTEGER END;
 BuildNode = POINTER TO RECORD name: Files.Name; next: BuildNode; deps: NameNode; state: INTEGER END;
VAR logMarks: BOOLEAN; failedAt: INTEGER;

PROCEDURE CompileRange* (text: TextModels.Model; beg,end: INTEGER; OUT error: BOOLEAN; OUT pos: INTEGER);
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
 error:=~V.CompileTextChecked(source^,n);
 i:=0;
 WHILE DevCPM.Diagnostic(i,number,offset) DO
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
 IF error THEN Log.String("ARM64 compilation failed")
 ELSE Log.String("ARM64 compilation succeeded") END;
 Log.Ln
END CompileRange;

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
BEGIN
 IF opt="" THEN Compile
 ELSE Log.String("ARM64 compiler: non-default options are not implemented"); Log.Ln END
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

PROCEDURE CompileNamed*(IN mod: ARRAY OF CHAR; OUT error: BOOLEAN);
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
 CompileRange(t,0,t.Length(),error,pos);
 IF error THEN
  IF logMarks THEN LogMarks(t,loc,name)
  ELSE Views.Open(v,loc,name,conv); DevMarkers.ShowFirstError(t,TextViews.any)
  END
 END
END CompileNamed;

(* Validate the whole bounded list before compiling anything. The legacy
   suffix options and selectors are intentionally rejected, not ignored. *)
PROCEDURE CompileList*(text: TextModels.Model; beg,end: INTEGER; OUT error: BOOLEAN);
 VAR copy: TextModels.Model; r: TextModels.Reader; w: TextModels.Writer;
     s: TextMappers.Scanner; i: INTEGER; first,last,node: NameNode;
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
  last:=node; s.Scan
 END;
 IF first=NIL THEN Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
 error:=FALSE; node:=first;
 WHILE (node#NIL)&~error DO failedAt:=node.pos; CompileNamed(node.name,error); node:=node.next END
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
 error:=TRUE; GetSource(node.name,v,loc,name,conv);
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
   IF (res=0)&(decl=node.name) THEN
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

PROCEDURE FindNode(list: BuildNode; IN name: ARRAY OF CHAR): BuildNode;
BEGIN
 WHILE (list#NIL)&(list.name#name) DO list:=list.next END;
 RETURN list
END FindNode;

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
 node.state:=1; dep:=node.deps;
 WHILE (dep#NIL)&~error DO
  next:=FindNode(all,dep.name);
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
  FOR i:=0 TO LEN(node.name$)-1 DO w.WriteChar(node.name[i]) END;
  w.WriteChar(TextModels.line)
 END
END Visit;

(* Explicit subsystem names, with normal CP/ODC source names.
   Wildcard and variant selectors are not yet supported. *)
PROCEDURE BuildList*(text: TextModels.Model; beg,end: INTEGER;
 OUT result: TextModels.Model; OUT error: BOOLEAN);
 VAR copy: TextModels.Model; r: TextModels.Reader; w: TextModels.Writer;
     s: TextMappers.Scanner; loc: Files.Locator; fi: Files.FileInfo;
     sub,mod: Files.Name; i,n,j: INTEGER; all,last,node: BuildNode; subs,entry: NameNode;
BEGIN
 ASSERT(text#NIL); ASSERT((beg>=0)&(beg<=end)&(end<=text.Length()));
 result:=NIL; error:=TRUE; copy:=TextModels.dir.New(); w:=copy.NewWriter(NIL);
 r:=text.NewReader(NIL); r.SetPos(beg);
 FOR i:=beg TO end-1 DO
  r.Read; IF r.view#NIL THEN RETURN END; w.WriteChar(r.char)
 END;
 s.ConnectTo(copy); s.Scan; all:=NIL; last:=NIL; subs:=NIL;
 WHILE s.type#TextMappers.eot DO
  IF (s.type#TextMappers.string) OR ~ValidName(s.string) THEN
   Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
  sub:=s.string$; NEW(entry); entry.name:=sub$; entry.next:=subs; subs:=entry;
  loc:=Files.dir.This(sub); loc:=loc.This("Mod");
  fi:=Files.dir.FileList(loc);
  IF loc.res#0 THEN Dialog.ShowParamMsg("#Dev:SourcefileNotFound",sub,"",""); RETURN END;
  WHILE fi#NIL DO
   IF (fi.type=Files.docType) OR (fi.type="cp") THEN
    n:=LEN(fi.name$)-LEN(fi.type$)-1;
    IF sub="System" THEN j:=0 ELSE j:=LEN(sub$) END;
    IF (n>0)&(j+n<LEN(mod)) THEN
     mod:=sub$; FOR i:=0 TO n-1 DO mod[j+i]:=fi.name[i] END; mod[j+n]:=0X;
     IF ValidName(mod) & (FindNode(all,mod)=NIL) THEN
      NEW(node); node.name:=mod$;
      IF all=NIL THEN all:=node ELSE last.next:=node END; last:=node
     END
    END
   END;
   fi:=fi.next
  END;
  s.Scan
 END;
 IF all=NIL THEN Dialog.ShowMsg("#Dev:NotOnlyFileNames"); RETURN END;
 node:=all; error:=FALSE;
 WHILE (node#NIL)&~error DO
  Header(node,error);
  IF error THEN Dialog.ShowParamMsg("#Dev:CannotOpenFile",node.name,"","") END;
  node:=node.next
 END;
 IF error THEN RETURN END;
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
