MODULE NativeLinInitSelect;
IMPORT Kernel, Log:=DevCompilerLog;
VAR appConfigProcedure*: Kernel.Name;
PROCEDURE Run*;
VAR m: Kernel.Module; res: INTEGER; importing, imported, obj: ARRAY 256 OF CHAR;
BEGIN
 appConfigProcedure:="NativeLinInitWitness.Setup";
 m:=Kernel.ThisMod("LinInit");
 Kernel.GetLoaderResult(res,importing,imported,obj);
 Log.String("LinInit returned unexpectedly: "); Log.Int(res); Log.Ln;
 Log.String(importing); Log.String(" -> "); Log.String(imported); Log.String(" "); Log.String(obj); Log.Ln;
 Kernel.Quit(1)
END Run;
END NativeLinInitSelect.
