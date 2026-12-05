MODULE NativeLinBackendsStart;
IMPORT Kernel, Gtk:=DarwinGtk2Native, StdWindows, StdDocuments, Log:=DevCompilerLog;
PROCEDURE Run*;
 VAR m: Kernel.Module; p: Kernel.Command; res: INTEGER;
 importing,imported,obj: ARRAY 256 OF CHAR;
BEGIN
 ASSERT(Gtk.InitCheck(0,0)#0);
 StdWindows.Init; StdDocuments.Install;
 m:=Kernel.ThisMod("NativeLinBackends");
 IF m=NIL THEN
  Kernel.GetLoaderResult(res,importing,imported,obj);
  Log.String("LinBackends loader result: "); Log.Int(res); Log.Ln;
  Log.String(importing); Log.String(" -> "); Log.String(imported); Log.String(" "); Log.String(obj); Log.Ln;
  Kernel.Quit(1); RETURN
 END;
 p:=Kernel.ThisCommand(m,"Run"); ASSERT(p#NIL); p()
END Run;
END NativeLinBackendsStart.
