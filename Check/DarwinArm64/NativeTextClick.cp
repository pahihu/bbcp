MODULE NativeTextClick;
(* Drives the real LinInit startup: New, Paste (macOS pasteboard), Select All and
   two clicks inside the document. Any trap shows as a TRAP REPORT on stdout. *)
IMPORT Kernel, Services, Dialog, Console, LinConsole;
VAR appConfigProcedure*: Kernel.Name;
  step: INTEGER;
TYPE Act = POINTER TO RECORD (Services.Action) END;

PROCEDURE Cmd (IN c: ARRAY OF CHAR);
  VAR res: INTEGER;
BEGIN
  Console.WriteStr("CALL "); Console.WriteStr(c); Console.WriteLn;
  Dialog.Call(c, "failed", res);
  Console.WriteStr("  res="); Console.WriteChar(CHR(ORD("0") + res MOD 10)); Console.WriteLn
END Cmd;

PROCEDURE (a: Act) Do;
BEGIN
  INC(step);
  IF step = 1 THEN Cmd("StdCmds.New"); Services.DoLater(a, Services.Ticks() + 2 * Services.resolution)
  ELSIF step = 2 THEN Cmd("StdCmds.Paste"); Services.DoLater(a, Services.Ticks() + 2 * Services.resolution)
  ELSIF step = 3 THEN Cmd("NativeTextClickSteps.Dump"); Cmd("StdCmds.SelectAll"); Services.DoLater(a, Services.Ticks() + 3 * Services.resolution)
  ELSIF step = 4 THEN Cmd("NativeTextClickSteps.Click"); Services.DoLater(a, Services.Ticks() + 2 * Services.resolution)
  ELSIF step = 5 THEN Cmd("NativeTextClickSteps.Dump"); Services.DoLater(a, Services.Ticks() + 2 * Services.resolution)
  ELSE Console.WriteStr("== final"); Console.WriteLn; Cmd("NativeTextClickSteps.Dump"); Kernel.Quit(0)
  END
END Do;

PROCEDURE Setup*;
  VAR a: Act; res: INTEGER;
BEGIN
  Dialog.Call("StdConfig.Setup", "failed", res);
  NEW(a); step := 0; Services.DoLater(a, Services.Ticks() + 3 * Services.resolution)
END Setup;

BEGIN
  appConfigProcedure := "NativeTextClick.Setup";
  Kernel.LoadMod("LinInit")
END NativeTextClick.
