MODULE NativeLinPrinters;
IMPORT Kernel, Ports, Printers, LinPrinters, StdDialog, Fonts, Font:=LinFonts, Log:=DevCompilerLog;
PROCEDURE Run*;
VAR p: Printers.Printer; port: Ports.Port; rd: Ports.Rider; copies,l,t,r,b,w,h,first,last,n: INTEGER; selection: BOOLEAN;
BEGIN
 Log.String("Printer install"); Log.Ln;
 LinPrinters.Install; ASSERT(Printers.dir#NIL); ASSERT(Printers.dir.Available());
 p:=Printers.dir.Default(); ASSERT(p=Printers.dir.Current());
 ASSERT(~LinPrinters.IsVirtual());
 Log.String("Printer orientation"); Log.Ln;
 p.SetOrientation(FALSE); p.GetRect(l,t,r,b); ASSERT(r-l<b-t);
 p.SetOrientation(TRUE); p.GetRect(l,t,r,b); ASSERT(r-l>b-t);
 port:=p.ThisPort(); port.GetSize(w,h); ASSERT((w>0)&(h>0));
 ASSERT(Ports.IsPrinterPort(port)); ASSERT(port.unit=Font.pixel);
 Log.String("Printer set output"); Log.Ln;
 LinPrinters.SetOutputFile("native-print-witness.pdf");
 Log.String("Printer open job"); Log.Ln;
 copies:=3; p.OpenJob(copies,"ARM64 PDF"); ASSERT((p.res=0)&(copies=1));
 ASSERT(~Printers.dir.Available());
 StdDialog.PrintDialog(TRUE,first,last,n,selection); ASSERT((n=0)&(first=0)&~selection);
 Log.String("Printer first page"); Log.Ln;
 p.OpenPage; ASSERT(p.res=0); rd:=port.NewRider();
 rd.DrawRect(1,1,40,40,Ports.fill,00000FFH);
 rd.DrawString(5,60,Ports.black,"ARM64 PDF",Fonts.dir.Default());
 p.ClosePage; ASSERT(p.res=0);
 Log.String("Printer second page"); Log.Ln;
 p.SetOrientation(FALSE); p.OpenPage; ASSERT(p.res=0);
 rd:=port.NewRider(); rd.DrawLine(1,1,40,40,2,Ports.black);
 Log.String("Printer close job"); Log.Ln;
 p.ClosePage; p.CloseJob; ASSERT(p.res=0);
 ASSERT(Printers.dir.Available()); Kernel.Collect;
 Log.String("Printer abort job"); Log.Ln;
 LinPrinters.SetOutputFile("native-print-aborted.pdf");
 p.OpenJob(copies,"Abort"); ASSERT(p.res=0); p.OpenPage;
 LinPrinters.Abort; ASSERT(p.res#0); ASSERT(Printers.dir.Available());
 Log.String("Original LinPrinters: directory, orientation, two PDF pages and abort OK"); Log.Ln
END Run;
END NativeLinPrinters.
