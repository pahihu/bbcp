MODULE DevCPCommand;
(** Headless command line for the directly linked ARM64 compiler. *)
IMPORT S:=SYSTEM, Kernel, Files, V:=DevCPVarm64, Log:=DevCompilerLog;
TYPE Name=Files.Name;

PROCEDURE Arg(argc: INTEGER; argv: LONGINT; index: INTEGER; OUT name: Name): BOOLEAN;
 VAR p: LONGINT; i: INTEGER; ch: SHORTCHAR;
BEGIN
 name:="";
 IF (index<0) OR (index>=argc) OR (argv=0) THEN RETURN FALSE END;
 S.GET(argv+8L*index,p); IF p=0 THEN RETURN FALSE END;
 i:=0; S.GET(p,ch);
 WHILE (ch#0X)&(i<LEN(name)-1) DO
  IF ORD(ch)>127 THEN RETURN FALSE END;
  name[i]:=ch; INC(i); S.GET(p+i,ch)
 END;
 name[i]:=0X; RETURN (ch=0X)&(i>0)
END Arg;

PROCEDURE Identifier(IN name: Name): BOOLEAN;
 VAR i,c: INTEGER;
BEGIN
 IF name="" THEN RETURN FALSE END;
 FOR i:=0 TO LEN(name$)-1 DO
  c:=ORD(name[i]);
  IF ~((c>=65)&(c<=90) OR (c>=97)&(c<=122) OR (i>0)&(c>=48)&(c<=57)) THEN RETURN FALSE END
 END;
 RETURN TRUE
END Identifier;

PROCEDURE Usage(): INTEGER;
BEGIN
 Log.String("Usage: bbcp compile source.cp [source.cp ...] | bbcp Module [Command]"); Log.Ln;
 RETURN 2
END Usage;

PROCEDURE Dispatch(argc: INTEGER; argv: LONGINT): INTEGER;
 VAR name,cmd: Name; i: INTEGER; m: Kernel.Module; proc: Kernel.Command;
BEGIN
 IF ~Arg(argc,argv,1,name) THEN RETURN Usage() END;
 IF name="compile" THEN
  IF argc<3 THEN RETURN Usage() END;
  FOR i:=2 TO argc-1 DO
   IF ~Arg(argc,argv,i,name) THEN RETURN Usage() END;
   IF ~V.CompileOCFChecked(name) THEN RETURN 1 END
  END;
  RETURN 0
 END;
 IF (argc>3) OR ~Identifier(name) THEN RETURN Usage() END;
 IF argc=3 THEN
  IF ~Arg(argc,argv,2,cmd) OR ~Identifier(cmd) THEN RETURN Usage() END
 END;
 m:=Kernel.ThisMod(name);
 IF m=NIL THEN Log.String("Cannot load module: "); Log.String(name); Log.Ln; RETURN 1 END;
 IF argc=3 THEN
  proc:=Kernel.ThisCommand(m,cmd);
  IF proc=NIL THEN Log.String("Not an exported command: "); Log.String(cmd); Log.Ln; RETURN 1 END;
  proc()
 END;
 RETURN 0
END Dispatch;

PROCEDURE Run*(argc: INTEGER; argv: LONGINT): INTEGER;
 VAR status: INTEGER;
BEGIN
 status:=Dispatch(argc,argv);
 Kernel.Quit(status);
 RETURN status
END Run;
END DevCPCommand.
