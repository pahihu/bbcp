MODULE DevCompiler;
(** Native ARM64 implementation of the original editor-facing commands.
    Keep the live TextModels document and the headless compiler independent. *)
IMPORT TextModels, TextViews, TextControllers, Dialog, Log, Kernel,
       Utf, Views, DevMarkers, DevCPM, DevCPT, V:=DevCPVarm64;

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

END DevCompiler.
