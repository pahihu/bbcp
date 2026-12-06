MODULE DevGuiCompile;
(** Native compiler command for the original graphical environment.
    Invoke DevGuiCompile.Compile in a command text. *)
IMPORT Files, Log, V := DevCPVarm64, Boot := DarwinBootFiles, LinDialogChooser;

PROCEDURE CompileFile* (name: Files.Name): BOOLEAN;
VAR ok: BOOLEAN;
BEGIN
 ok:=V.CompileOCFChecked(name);
 IF ok THEN Log.String("ARM64 compilation succeeded: ")
 ELSE Log.String("ARM64 compilation failed: ") END;
 Log.String(name); Log.Ln; RETURN ok
END CompileFile;

PROCEDURE Compile*;
 VAR loc: Files.Locator; name, path: Files.Name; i,j,n: INTEGER; ok: BOOLEAN;
BEGIN
 loc := NIL; name := "";
 LinDialogChooser.GetFileSpec(0,loc,name);
 IF (loc=NIL) OR (name="") THEN RETURN END;
 IF ~Boot.GetLocatorPath(loc,path) THEN
  Log.String("ARM64 compiler: not a native file"); Log.Ln; RETURN
 END;
 i:=LEN(path$); n:=LEN(name$);
 IF (i>0)&(path[i-1]#"/") THEN
  IF i>=LEN(path)-1 THEN RETURN END;
  path[i]:="/"; INC(i)
 END;
 IF n>LEN(path)-1-i THEN
  Log.String("ARM64 compiler: source path too long"); Log.Ln; RETURN
 END;
 FOR j:=0 TO n-1 DO path[i+j]:=name[j] END;
 path[i+n]:=0X;
 ok:=CompileFile(path)
END Compile;

END DevGuiCompile.
