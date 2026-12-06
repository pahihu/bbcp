MODULE NativeLinInitWitness;
IMPORT SYSTEM, Kernel, Dialog, Services, Loop, Windows, StdWindows, StdDocuments,
 Fonts, StdRegistry, Printers, StdRasters, StdCmds, LinFonts, LinGui,
 GLib:=LinGtk2GLib, Log:=DevCompilerLog;
TYPE Action=POINTER TO RECORD (Services.Action) END;
VAR ticks, actions: INTEGER; timer: GLib.guint; configured: BOOLEAN;
PROCEDURE (a: Action) Do;
BEGIN
 INC(actions);
 ASSERT(Dialog.exit); Dialog.RequestExit(FALSE)
END Do;
PROCEDURE [ccall] Tick(data: GLib.gpointer): GLib.gboolean;
BEGIN
 ASSERT(data=100000001L); INC(ticks);
 IF ticks>=3 THEN
  ASSERT(actions=1); ASSERT(Loop.quantum=Dialog.idlePeriod);
  ASSERT(Windows.dir.First()=NIL);
  timer:=0; Dialog.RequestExit(TRUE); RETURN 0
 END;
 RETURN 1
END Tick;
PROCEDURE Setup*;
VAR a: Action;
BEGIN
 ASSERT(Fonts.dir#NIL); ASSERT(LinFonts.pixel>0); ASSERT(StdRegistry.Ready());
 ASSERT(Dialog.callHook#NIL); ASSERT(Dialog.languageHook#NIL); ASSERT(Dialog.extCallHook#NIL);
 ASSERT(StdWindows.backendDir#NIL); ASSERT(StdCmds.clipboardHook#NIL);
 ASSERT(StdWindows.guardedCloseHook#NIL);
 ASSERT(Printers.dir#NIL); ASSERT(StdRasters.CanHandle("png"));
 StdWindows.Init; StdDocuments.Install;
 ASSERT(Windows.dir#NIL); ASSERT(Windows.dir.First()=NIL);
 configured:=TRUE; NEW(a); Services.DoLater(a,Services.immediately);
 timer:=GLib.g_timeout_add(1,SYSTEM.ADR(Tick),100000001L); ASSERT(timer#0);
 Log.String("Original LinInit: configuration, platform hooks and directories ready"); Log.Ln
END Setup;
CLOSE
 ASSERT(configured); ASSERT(ticks>=3); ASSERT(actions=1); ASSERT(timer=0);
 Log.String("Original LinInit: idle loop, exit guard and Kernel.Quit terminator OK"); Log.Ln
END NativeLinInitWitness.
