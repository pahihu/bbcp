MODULE NativeLinPrintPorts;
IMPORT SYSTEM, Kernel, Ports, Fonts, LinFonts, P:=LinPrintPorts, C:=LinCairo, Log:=DevCompilerLog;
VAR surface: C.cairo_surface_t; stride: INTEGER;
PROCEDURE Pixel(x,y: INTEGER): INTEGER;
VAR v: INTEGER;
BEGIN
 C.cairo_surface_flush(surface);
 SYSTEM.GET(C.cairo_image_surface_get_data(surface)+y*stride+x*4,v);
 RETURN v
END Pixel;
PROCEDURE Run*;
VAR p: P.Port; rd: P.Rider; base: Ports.Rider; f: Fonts.Font;
    w,h,l,t,r,b,x,i,y: INTEGER; pts: ARRAY 4 OF Ports.Point; ink: BOOLEAN;
BEGIN
 surface:=C.cairo_image_surface_create(C.CAIRO_FORMAT_ARGB32,128,96);
 ASSERT(C.cairo_surface_status(surface)=0);
 stride:=C.cairo_image_surface_get_stride(surface);
 NEW(p); p.Init(LinFonts.pixel,TRUE); p.SetSize(128,96);
 p.cr:=C.cairo_create(surface); ASSERT(C.cairo_status(p.cr)=0);
 p.GetSize(w,h); ASSERT((w=128)&(h=96));
 rd:=p.NewRider(); base:=rd; ASSERT(base.Base()=p);
 base.DrawRect(0,0,128,96,Ports.fill,Ports.white);
 base.SetRect(10,10,40,40); base.GetRect(l,t,r,b);
 ASSERT((l=10)&(t=10)&(r=40)&(b=40));
 base.DrawRect(0,0,50,50,Ports.fill,00000FFH);
 ASSERT(Pixel(20,20)=0FFFF0000H); ASSERT(Pixel(5,5)=0FFFFFFFFH);
 base.SetRect(0,0,128,96);
 base.DrawOval(50,10,80,40,Ports.fill,000FF00H);
 ASSERT(Pixel(65,25)=0FF00FF00H);
 base.DrawLine(10,50,40,50,4,Ports.black); ASSERT(Pixel(20,50)=0FF000000H);
 pts[0].x:=50; pts[0].y:=50; pts[1].x:=70; pts[1].y:=50;
 pts[2].x:=70; pts[2].y:=70; pts[3].x:=90; pts[3].y:=70;
 base.DrawPath(pts,4,4,Ports.black,Ports.openBezier);
 ASSERT(Pixel(50,50)#0FFFFFFFFH); ASSERT(Pixel(89,69)#0FFFFFFFFH);
 f:=Fonts.dir.This("Sans",12*Fonts.point,{},Fonts.normal);
 x:=base.CharPos(0,3,"Hello",f); ASSERT(x>0);
 i:=base.CharIndex(0,x,"Hello",f); ASSERT(i=3);
 ASSERT(base.SCharPos(0,3,"Hello",f)=x);
 ASSERT(base.SCharIndex(0,x,"Hello",f)=3);
 Kernel.Collect;
 base.DrawString(5,90,Ports.black,"árvíz",f);
 base.DrawSString(70,90,Ports.black,"Hello",f);
 ink:=FALSE; FOR y:=75 TO 94 DO FOR x:=5 TO 60 DO
  IF Pixel(x,y)#0FFFFFFFFH THEN ink:=TRUE END
 END END; ASSERT(ink);
 ink:=FALSE; FOR y:=75 TO 94 DO FOR x:=70 TO 127 DO
  IF Pixel(x,y)#0FFFFFFFFH THEN ink:=TRUE END
 END END; ASSERT(ink);
 ASSERT(C.cairo_status(p.cr)=0);
 C.cairo_destroy(p.cr); p.cr:=NIL; C.cairo_surface_destroy(surface); surface:=NIL;
 Log.String("Original LinPrintPorts: virtual rider, clipping, RGB, oval, line, Bezier, Pango and GC OK"); Log.Ln
END Run;
END NativeLinPrintPorts.
