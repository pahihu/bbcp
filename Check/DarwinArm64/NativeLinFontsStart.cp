MODULE NativeLinFontsStart;
IMPORT Kernel, Gtk:=DarwinGtk2Native, Log:=DevCompilerLog;
PROCEDURE Run*;
 VAR m: Kernel.Module; p: Kernel.Command; res: INTEGER;
 importing,imported,obj: ARRAY 256 OF CHAR;
BEGIN
 IF Gtk.InitCheck(0,0)=0 THEN
  Log.String("GTK2 could not connect to a display"); Log.Ln; Kernel.Quit(1); RETURN
 END;
 m:=Kernel.ThisMod("NativeLinFonts");
 IF m=NIL THEN
  Kernel.GetLoaderResult(res,importing,imported,obj);
  Log.String("LinFonts loader result: "); Log.Int(res); Log.Ln;
  Log.String(importing); Log.String(" -> "); Log.String(imported); Log.String(" "); Log.String(obj); Log.Ln;
  Kernel.Quit(1); RETURN
 END;
 p:=Kernel.ThisCommand(m,"Run"); ASSERT(p#NIL); p()
END Run;
END NativeLinFontsStart.
