MODULE NativeLinBackendsStart;
IMPORT Kernel, Fonts, Gtk:=DarwinGtk2Native, StdWindows, StdDocuments, Log:=DevCompilerLog;
PROCEDURE Start(IN name: ARRAY OF CHAR);
 VAR m: Kernel.Module; p: Kernel.Command; res: INTEGER;
 importing,imported,obj: ARRAY 256 OF CHAR;
BEGIN
 ASSERT(Gtk.InitCheck(0,0)#0);
 (* The original TextModels initial attributes require Fonts.dir.
    Load the native GTK font directory before any menu/text imports. *)
 m:=Kernel.ThisMod("DarwinHostCall"); ASSERT(m#NIL,19);
 m:=Kernel.ThisMod("LinFonts"); ASSERT(m#NIL,20);
 ASSERT(Fonts.dir#NIL,21);
 Log.String("LinBackends font directory installed"); Log.Ln;
 StdWindows.Init; StdDocuments.Install;
 Log.String("LinBackends window/document framework initialized"); Log.Ln;
 m:=Kernel.ThisMod(name);
 IF m=NIL THEN
  Kernel.GetLoaderResult(res,importing,imported,obj);
  Log.String("LinBackends loader result: "); Log.Int(res); Log.Ln;
  Log.String(importing); Log.String(" -> "); Log.String(imported); Log.String(" "); Log.String(obj); Log.Ln;
  Kernel.Quit(1); RETURN
 END;
 p:=Kernel.ThisCommand(m,"Run"); ASSERT(p#NIL); p()
END Start;
PROCEDURE Run*;
BEGIN Start("NativeLinBackends") END Run;
PROCEDURE Clipboard*;
BEGIN Start("NativeLinClipboard") END Clipboard;
PROCEDURE Messages*;
BEGIN Start("NativeLinDialogMessages") END Messages;
PROCEDURE Menus*;
BEGIN Start("NativeStdMenus") END Menus;
END NativeLinBackendsStart.
