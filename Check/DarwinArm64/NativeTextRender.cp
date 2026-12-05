MODULE NativeTextRender;
IMPORT S:=SYSTEM, C:=DarwinCairoNative, P:=DarwinHostPorts, DarwinHostFonts,
 NativeTestCall, Ports, Views, TextViews, TextModels, Documents, DevCompilerLog;
CONST width=480; height=200;
PROCEDURE Run*;
 VAR surface,cr,data: S.ADDRESS; port: P.Port; root: Views.RootFrame;
 t: TextModels.Model; v: TextViews.View; doc: Documents.Document;
 x,y,stride,pixel,ink,dark,l,top,r,b: INTEGER; rd,other: Ports.Rider; path: ARRAY 64 OF SHORTCHAR;
BEGIN
 surface:=C.ImageSurface(C.argb32,width,height); ASSERT(C.SurfaceStatus(surface)=0);
 cr:=C.Create(surface); ASSERT(C.Status(cr)=0); C.SourceRGB(cr,1.0,1.0,1.0); C.Paint(cr);
 port:=P.Attach(cr,width,height);
 rd:=port.NewRider(); other:=port.NewRider();
 rd.SetRect(10,10,20,20); rd.Move(5,5); rd.GetRect(l,top,r,b);
 ASSERT((l=15)&(top=15)&(r=25)&(b=25));
 rd.DrawRect(0,0,width,height,Ports.fill,Ports.red);
 other.GetRect(l,top,r,b); ASSERT((l=0)&(top=0)&(r=width)&(b=height));
 C.SurfaceFlush(surface); data:=C.ImageData(surface); stride:=C.ImageStride(surface);
 S.GET(data+LONG(stride)*16+4L*16,pixel); ASSERT(pixel=0FFFF0000H);
 S.GET(data+LONG(stride)*14+4L*16,pixel); ASSERT(pixel=-1);
 S.GET(data+LONG(stride)*16+4L*25,pixel); ASSERT(pixel=-1);
 other.DrawRect(0,0,width,height,Ports.fill,Ports.white);
 t:=TextModels.dir.NewFromString("Original BlackBox TextView on ARM64");
 v:=TextViews.dir.New(t); doc:=Documents.dir.New(v,width*Ports.point,height*Ports.point);
 NEW(root); root.ConnectTo(port); Views.SetRoot(root,v,FALSE,{}); Views.AdaptRoot(root);
 Views.RestoreRoot(root,0,0,width*Ports.point,height*Ports.point);
 C.SurfaceFlush(surface); data:=C.ImageData(surface); stride:=C.ImageStride(surface);
 ink:=0; dark:=0;
 FOR y:=0 TO height-1 DO
  FOR x:=0 TO width-1 DO
   S.GET(data+LONG(stride)*y+4L*x,pixel); IF pixel#-1 THEN INC(ink) END; IF pixel=0FF000000H THEN INC(dark) END
  END
 END;
 ASSERT((ink>100)&(ink<width*height DIV 4)&(dark>10));
 path:="NativeTextRender.png"; ASSERT(C.WritePNG(surface,S.ADR(path))=0);
 P.Detach(port); C.Destroy(cr); C.SurfaceDestroy(surface);
 DevCompilerLog.String("Original TextView rendered through native Cairo Rider"); DevCompilerLog.Ln
END Run;
END NativeTextRender.
