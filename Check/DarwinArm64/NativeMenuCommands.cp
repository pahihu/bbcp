MODULE NativeMenuCommands;
(* Drives the real LinInit startup and runs the commands of menu entries that
   previously failed (missing control frames, text/debug commands, documentation
   and the Obx examples). Each command must succeed, open exactly one more
   window, and raise no trap. Output is checked by run-native-menu-commands. *)
IMPORT SYSTEM, Kernel, Services, Dialog, Windows, Console, LinConsole;
VAR appConfigProcedure*: Kernel.Name;
  cmd: ARRAY 256 OF CHAR; cres: INTEGER;
  step: INTEGER;
TYPE Act = POINTER TO RECORD (Services.Action) END;

PROCEDURE Count (): INTEGER;
  VAR w: Windows.Window; n: INTEGER;
BEGIN
  n := 0; w := Windows.dir.First();
  WHILE w # NIL DO INC(n); w := Windows.dir.Next(w) END;
  RETURN n
END Count;

PROCEDURE Guarded (a, b, c: SYSTEM.ADDRESS);
BEGIN Dialog.Call(cmd, "failed", cres)
END Guarded;

PROCEDURE Cmd (IN c: ARRAY OF CHAR; opens: BOOLEAN);
  VAR res, before, after: INTEGER;
BEGIN
  Console.WriteStr("CALL "); Console.WriteStr(c); Console.WriteLn;
  before := Count();
  cmd := c$; cres := -1; Kernel.Try(Guarded, 0, 0, 0); res := cres;
  after := Count();
  Console.WriteStr("  res="); Console.WriteChar(CHR(ORD("0") + res MOD 10));
  Console.WriteStr(" windows="); Console.WriteChar(CHR(ORD("0") + (after - before) MOD 10)); Console.WriteLn;
  IF res # 0 THEN Console.WriteStr("FAILED "); Console.WriteStr(c); Console.WriteLn END;
  IF opens & (after # before + 1) THEN Console.WriteStr("NOWINDOW "); Console.WriteStr(c); Console.WriteLn END
END Cmd;

PROCEDURE (a: Act) Do;
BEGIN
  INC(step);
  IF step = 1 THEN Cmd("StdCmds.New", TRUE)
  ELSIF step = 2 THEN Cmd("StdCmds.OpenToolDialog('System/Rsrc/About', 'About BlackBox')", TRUE)
  ELSIF step = 3 THEN Cmd("StdDialog.OpenPrefDialog", TRUE)
  ELSIF step = 4 THEN Cmd("TextCmds.InitFindDialog; StdCmds.OpenToolDialog('Text/Rsrc/Cmds', 'Find / Replace')", TRUE)
  ELSIF step = 5 THEN Cmd("DevDebug.ShowLoadedModules", TRUE)
  ELSIF step = 6 THEN Cmd("StdCmds.OpenAuxDialog('Docu/Help', 'Help Contents')", TRUE)
  ELSIF step = 7 THEN Cmd("StdCmds.OpenBrowser('Docu/CP-Lang', 'Language Report')", TRUE)
  ELSIF step = 8 THEN Cmd("StdCmds.OpenBrowser('Obx/Docu/Sys-Map', 'Examples')", TRUE)
  ELSIF step = 9 THEN Cmd("ObxHello0.Do", FALSE)
  ELSIF step = 10 THEN Cmd("StdCmds.New", TRUE)
  ELSIF step = 11 THEN Cmd("NativeMenuCommandsSteps.SetText('Files')", FALSE)
  ELSIF step = 12 THEN Cmd("DevBrowser.ShowInterface('')", TRUE)
  ELSIF step = 13 THEN Cmd("StdCmds.New", TRUE)
  ELSIF step = 14 THEN Cmd("NativeMenuCommandsSteps.SetText('MODULE AnalyzeMe; VAR x: INTEGER; PROCEDURE P*; BEGIN x := 1 END P; END AnalyzeMe.')", FALSE)
  ELSIF step = 15 THEN Cmd("DevAnalyzer.Analyze", FALSE)
  ELSE Console.WriteStr("== final"); Console.WriteLn; Kernel.Quit(0); RETURN
  END;
  Services.DoLater(a, Services.Ticks() + 2 * Services.resolution)
END Do;

PROCEDURE Setup*;
  VAR a: Act; res: INTEGER;
BEGIN
  Dialog.Call("StdConfig.Setup", "failed", res);
  NEW(a); step := 0; Services.DoLater(a, Services.Ticks() + 3 * Services.resolution)
END Setup;

BEGIN
  appConfigProcedure := "NativeMenuCommands.Setup";
  Kernel.LoadMod("LinInit")
END NativeMenuCommands.
