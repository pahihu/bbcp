MODULE NativeLinDialogHooksStart;
IMPORT Kernel, Fonts, Gtk:=DarwinGtk2Native, Log:=DevCompilerLog;
PROCEDURE Run*;
VAR m: Kernel.Module; p: Kernel.Command; r: INTEGER; importing,imported,obj: ARRAY 256 OF CHAR;
BEGIN
 ASSERT(Gtk.InitCheck(0,0)#0);
 m:=Kernel.ThisMod("DarwinHostCall"); ASSERT(m#NIL);
 m:=Kernel.ThisMod("LinFonts"); ASSERT((m#NIL)&(Fonts.dir#NIL));
 m:=Kernel.ThisMod("NativeLinDialogHooks");
 IF m=NIL THEN
  Kernel.GetLoaderResult(r,importing,imported,obj);
  Log.Int(r); Log.Ln; Log.String(importing); Log.String(" -> "); Log.String(imported); Log.Ln;
  Kernel.Quit(1); RETURN
 END;
 p:=Kernel.ThisCommand(m,"Run"); ASSERT(p#NIL); p()
END Run;
END NativeLinDialogHooksStart.
