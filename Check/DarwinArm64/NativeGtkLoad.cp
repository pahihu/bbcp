MODULE NativeGtkLoad;
(* Keep the seed compiler unchanged, but report the original loader result
   for a failed GUI import rather than only "Cannot load module". *)
IMPORT Kernel, Log:=DevCompilerLog;
PROCEDURE Start(IN command: ARRAY OF CHAR);
 VAR m: Kernel.Module; proc: Kernel.Command; res: INTEGER;
 importing,imported,object: ARRAY 256 OF CHAR;
BEGIN
 m:=Kernel.ThisMod("DarwinGtkDocument");
 IF m=NIL THEN
  Kernel.GetLoaderResult(res,importing,imported,object);
  Log.String("DarwinGtkDocument loader result: "); Log.Int(res); Log.Ln;
  Log.String("  importing: "); Log.String(importing); Log.Ln;
  Log.String("  imported:  "); Log.String(imported); Log.Ln;
  Log.String("  object:    "); Log.String(object); Log.Ln;
  Kernel.Quit(1); RETURN
 END;
 proc:=Kernel.ThisCommand(m,command);
 IF proc=NIL THEN Log.String("Missing GUI command: "); Log.String(command); Log.Ln;
  Kernel.Quit(1); RETURN
 END;
 proc()
END Start;
PROCEDURE Run*;
BEGIN Start("Run") END Run;
PROCEDURE Smoke*;
BEGIN Start("Smoke") END Smoke;
END NativeGtkLoad.
