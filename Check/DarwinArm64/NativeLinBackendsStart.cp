MODULE NativeLinBackendsStart;
IMPORT Kernel, Fonts, Gtk:=DarwinGtk2Native, StdWindows, StdDocuments, Log:=DevCompilerLog;
PROCEDURE StartCommand(IN name, command: ARRAY OF CHAR; initialize, interpret: BOOLEAN);
 VAR m: Kernel.Module; p: Kernel.Command; res: INTEGER;
 importing,imported,obj: ARRAY 256 OF CHAR;
BEGIN
 IF name="NativeStdConfig" THEN
  m:=Kernel.ThisMod("LinGui"); ASSERT(m#NIL,25);
  p:=Kernel.ThisCommand(m,"Start"); ASSERT(p#NIL,26); p();
  m:=Kernel.ThisMod("LinConsole"); ASSERT(m#NIL,27)
 ELSE ASSERT(Gtk.InitCheck(0,0)#0)
 END;
 (* The original TextModels initial attributes require Fonts.dir.
    Load the native GTK font directory before any menu/text imports. *)
 IF interpret THEN
  m:=Kernel.ThisMod("StdInterpreter")
 ELSE m:=Kernel.ThisMod("DarwinHostCall")
 END;
 ASSERT(m#NIL,19);
 IF name="NativeStdConfig" THEN
  m:=Kernel.ThisMod("LinRegistry"); ASSERT(m#NIL,22)
 END;
 m:=Kernel.ThisMod("LinFonts"); ASSERT(m#NIL,20);
 ASSERT(Fonts.dir#NIL,21);
 IF name="NativeStdConfig" THEN
  m:=Kernel.ThisMod("LinDates"); ASSERT(m#NIL,23);
  m:=Kernel.ThisMod("LinLang"); ASSERT(m#NIL,24)
 END;
 Log.String("LinBackends font directory installed"); Log.Ln;
 IF initialize THEN
  StdWindows.Init; StdDocuments.Install;
  Log.String("LinBackends window/document framework initialized"); Log.Ln
 END;
 m:=Kernel.ThisMod(name);
 IF m=NIL THEN
  Kernel.GetLoaderResult(res,importing,imported,obj);
  Log.String("LinBackends loader result: "); Log.Int(res); Log.Ln;
  Log.String(importing); Log.String(" -> "); Log.String(imported); Log.String(" "); Log.String(obj); Log.Ln;
  Kernel.Quit(1); RETURN
 END;
 p:=Kernel.ThisCommand(m,command); ASSERT(p#NIL); p()
END StartCommand;
PROCEDURE StartImpl(IN name: ARRAY OF CHAR; initialize, interpret: BOOLEAN);
BEGIN StartCommand(name,"Run",initialize,interpret) END StartImpl;
PROCEDURE Start(IN name: ARRAY OF CHAR);
BEGIN StartImpl(name,TRUE,FALSE) END Start;
PROCEDURE Run*;
BEGIN Start("NativeLinBackends") END Run;
PROCEDURE Clipboard*;
BEGIN Start("NativeLinClipboard") END Clipboard;
PROCEDURE Messages*;
BEGIN Start("NativeLinDialogMessages") END Messages;
PROCEDURE Menus*;
BEGIN Start("NativeStdMenus") END Menus;
PROCEDURE MenuResources*;
BEGIN Start("NativeMenuResources") END MenuResources;
PROCEDURE Config*;
BEGIN StartImpl("NativeStdConfig",FALSE,TRUE) END Config;
PROCEDURE InterpreterMenus*;
BEGIN StartImpl("NativeInterpreterMenus",TRUE,TRUE) END InterpreterMenus;
PROCEDURE Printers*;
BEGIN Start("NativeLinPrinters") END Printers;
PROCEDURE PlatformConfig*;
BEGIN StartCommand("NativeStdConfig","Platform",FALSE,TRUE) END PlatformConfig;
END NativeLinBackendsStart.
