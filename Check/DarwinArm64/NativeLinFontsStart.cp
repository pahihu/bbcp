MODULE NativeLinFontsStart;
IMPORT Kernel, Gtk:=DarwinGtk2Native, Log:=DevCompilerLog;
PROCEDURE StartCommand(IN name, command: ARRAY OF CHAR);
 VAR m: Kernel.Module; p: Kernel.Command; res: INTEGER;
 importing,imported,obj: ARRAY 256 OF CHAR;
BEGIN
 IF Gtk.InitCheck(0,0)=0 THEN
  Log.String("GTK2 could not connect to a display"); Log.Ln; Kernel.Quit(1); RETURN
 END;
 m:=Kernel.ThisMod(name);
 IF m=NIL THEN
  Kernel.GetLoaderResult(res,importing,imported,obj);
  Log.String(name); Log.String(" loader result: "); Log.Int(res); Log.Ln;
  Log.String(importing); Log.String(" -> "); Log.String(imported); Log.String(" "); Log.String(obj); Log.Ln;
  Kernel.Quit(1); RETURN
 END;
 p:=Kernel.ThisCommand(m,command); ASSERT(p#NIL); p()
END StartCommand;
PROCEDURE Start(IN name: ARRAY OF CHAR);
BEGIN StartCommand(name,"Run") END Start;
PROCEDURE Run*;
BEGIN Start("NativeLinFonts") END Run;
PROCEDURE Ports*;
BEGIN Start("NativeLinPorts") END Ports;
PROCEDURE Signals*;
BEGIN Start("NativeLinSignalWindow") END Signals;
PROCEDURE Mechanisms*;
BEGIN Start("NativeLinMechanisms") END Mechanisms;
PROCEDURE PrintPorts*;
BEGIN Start("NativeLinPrintPorts") END PrintPorts;
PROCEDURE Rasters*;
BEGIN Start("NativeLinRastersPng") END Rasters;
PROCEDURE RasterScreen*;
BEGIN StartCommand("NativeLinRastersPng","Screen") END RasterScreen;
END NativeLinFontsStart.
