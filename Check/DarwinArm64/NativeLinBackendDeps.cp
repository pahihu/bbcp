MODULE NativeLinBackendDeps;
IMPORT Kernel, Fonts, StdWindows, StdDocuments, Log:=DevCompilerLog;
PROCEDURE Load(IN name: ARRAY OF CHAR);
 VAR m: Kernel.Module; res: INTEGER; importing,imported,obj: ARRAY 256 OF CHAR;
BEGIN
 m:=Kernel.ThisMod(name);
 IF m=NIL THEN
  Kernel.GetLoaderResult(res,importing,imported,obj);
  Log.String("Backend dependency loader result: "); Log.Int(res); Log.Ln;
  Log.String(importing); Log.String(" -> "); Log.String(imported); Log.String(" "); Log.String(obj); Log.Ln;
  Kernel.Quit(1); RETURN
 END;
 Log.String("Backend dependency initialized: "); Log.String(name); Log.Ln
END Load;
PROCEDURE CheckLoaded(IN name: ARRAY OF CHAR);
BEGIN
 ASSERT(Kernel.ThisLoadedMod(name)#NIL);
 Log.String("Backend dependency initialized: "); Log.String(name); Log.Ln
END CheckLoaded;
PROCEDURE Run*;
BEGIN
 Load("DarwinHostCall");
 Load("LinFonts"); ASSERT(Fonts.dir#NIL);
 StdWindows.Init; StdDocuments.Install;
 (* Match the production bootstrap: do not preload its dependencies
    separately, since that could conceal a loader ordering regression. *)
 Load("NativeLinBackends"); ASSERT(StdWindows.backendDir#NIL);
 CheckLoaded("StdDialog"); CheckLoaded("StdApi"); CheckLoaded("StdCmds");
 CheckLoaded("StdLinks"); CheckLoaded("StdMenuTool"); CheckLoaded("LinFileDrops");
 CheckLoaded("LinBackends");
 Kernel.Collect;
 ASSERT(Fonts.dir#NIL);
 Log.String("Original backend dependency initialization order OK"); Log.Ln
END Run;
PROCEDURE Clipboard*;
 VAR m: Kernel.Module; p: Kernel.Command;
BEGIN Run; Load("NativeLinClipboard"); m:=Kernel.ThisLoadedMod("NativeLinClipboard");
 p:=Kernel.ThisCommand(m,"Run"); ASSERT(p#NIL); p()
END Clipboard;
PROCEDURE Printers*;
VAR m: Kernel.Module; p: Kernel.Command;
BEGIN
 Run; Load("NativeLinPrinters"); m:=Kernel.ThisLoadedMod("NativeLinPrinters");
 p:=Kernel.ThisCommand(m,"Run"); ASSERT(p#NIL); p()
END Printers;
PROCEDURE Config*;
VAR m: Kernel.Module; p: Kernel.Command;
BEGIN
 Load("StdInterpreter"); Load("LinFonts"); ASSERT(Fonts.dir#NIL);
 StdWindows.Init; StdDocuments.Install;
 Load("NativeLinConfig"); m:=Kernel.ThisLoadedMod("NativeLinConfig");
 p:=Kernel.ThisCommand(m,"Run"); ASSERT(p#NIL); p()
END Config;
END NativeLinBackendDeps.
