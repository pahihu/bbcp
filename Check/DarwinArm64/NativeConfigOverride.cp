MODULE NativeConfigOverride;
IMPORT Kernel, Printers, StdRasters, Ports;
VAR appConfigProcedure*: Kernel.Name;
    called*: INTEGER;
    directory*: Printers.Directory;
PROCEDURE Setup*;
VAR p: Printers.Printer; w,h: INTEGER;
BEGIN
 ASSERT(StdRasters.CanHandle("PNG"));
 ASSERT(Printers.dir#NIL); ASSERT(Printers.dir.Available());
 directory:=Printers.dir; p:=directory.Current();
 ASSERT(p#NIL); ASSERT(Ports.IsPrinterPort(p.ThisPort()));
 p.ThisPort().GetSize(w,h); ASSERT((w>0)&(h>0));
 INC(called)
END Setup;
BEGIN
 appConfigProcedure:="NativeConfigOverride.Setup"
END NativeConfigOverride.
