MODULE NativeLinConfig;
IMPORT Kernel, Meta, Dialog, StdInterpreter, LinInitConfig, StdRasters, Printers, StdDialog,
 LinPrinters, Log:=DevCompilerLog;
TYPE Value=RECORD (Meta.Value) n: INTEGER END;
PROCEDURE Run*;
VAR config: Kernel.Name; m: Kernel.Module; modItem, item: Meta.Item;
 v: Value; ok: BOOLEAN; p: Printers.Printer; directory: Printers.Directory;
 copies,first,last,n: INTEGER; selected: BOOLEAN;
BEGIN
 ASSERT(~StdRasters.CanHandle("PNG")); ASSERT(Printers.dir=NIL);
 LinInitConfig.Select(config); ASSERT(config="StdConfig.Setup");
 m:=Kernel.ThisMod("NativeConfigWrong"); ASSERT(m#NIL);
 LinInitConfig.Select(config); ASSERT(config="StdConfig.Setup");
 Log.String("Original LinInit config selection: default and wrong-type rejection OK"); Log.Ln;
 m:=Kernel.ThisMod("NativeConfigOverride"); ASSERT(m#NIL);
 LinInitConfig.Select(config); ASSERT(config="NativeConfigOverride.Setup");
 LinInitConfig.Configure;
 Meta.Lookup("NativeConfigOverride", modItem); modItem.Lookup("called",item);
 item.GetVal(v,ok); ASSERT(ok); ASSERT(v.n=1);
 ASSERT(StdRasters.CanHandle("png")); ASSERT(~StdRasters.CanHandle("jpg"));
 directory:=Printers.dir; ASSERT(directory#NIL); p:=directory.Current();
 ASSERT(p#NIL); ASSERT(directory.Available());
 (* Noninteractive dispatch of the installed original print hook. *)
 LinPrinters.SetOutputFile("native-config-aborted.pdf");
 copies:=2; p.OpenJob(copies,"Configuration witness"); ASSERT((p.res=0)&(copies=1));
 StdDialog.PrintDialog(TRUE,first,last,n,selected);
 ASSERT((n=0)&(first=0)&~selected);
 LinPrinters.Abort; ASSERT(p.res#0); ASSERT(directory.Available());
 Kernel.Collect; ASSERT(Printers.dir=directory); ASSERT(StdRasters.CanHandle("PNG"));
 Log.String("Original LinConfig: default/override selection, pre-config raster/printer install, print hook and post-config state OK"); Log.Ln
END Run;
END NativeLinConfig.
