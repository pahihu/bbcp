MODULE NativePangoDrawing;
IMPORT S:=SYSTEM, C:=DarwinCairoNative, D:=DarwinHostDrawing, Fonts, Ports, DevCompilerLog;
CONST width=320; height=120;
PROCEDURE Run*;
 VAR surface,cr,data: S.ADDRESS; stride,x,y,ink,pixel: INTEGER;
     font: Fonts.Font; face: Fonts.Typeface; path: ARRAY 64 OF SHORTCHAR;
     s: ARRAY 16 OF CHAR;
BEGIN
 surface:=C.ImageSurface(C.argb32,width,height); ASSERT(C.SurfaceStatus(surface)=0);
 cr:=C.Create(surface); ASSERT(C.Status(cr)=0);
 C.SourceRGB(cr,1.0,1.0,1.0); C.Paint(cr);
 D.FillRect(cr,10*Fonts.point,10*Fonts.point,310*Fonts.point,110*Fonts.point,Ports.grey12);
 face:="Sans"; font:=Fonts.dir.This(face,18*Fonts.point,{},Fonts.normal);
 s:="BlackBox  ARM64"; s[9]:=03A9X;
 D.DrawString(cr,20*Fonts.point,45*Fonts.point,Ports.black,s,font);
 font:=Fonts.dir.This(face,13*Fonts.point,{Fonts.italic,Fonts.underline},Fonts.normal);
 D.DrawString(cr,20*Fonts.point,75*Fonts.point,Ports.blue,"Native Pango",font);
 ASSERT(C.Status(cr)=0); C.SurfaceFlush(surface); data:=C.ImageData(surface);
 stride:=C.ImageStride(surface); ASSERT((data#0)&(stride>=width*4));
 S.GET(data,pixel); ASSERT(pixel=-1);
 S.GET(data+LONG(stride)*15+4L*15,pixel); ASSERT(pixel=0FFE0E0E0H);
 ink:=0;
 FOR y:=20 TO 80 DO
  FOR x:=20 TO 300 DO
   S.GET(data+LONG(stride)*y+4L*x,pixel);
   IF pixel#0FFE0E0E0H THEN INC(ink) END
  END
 END;
 ASSERT(ink>200);
 path:="NativePangoDrawing.png"; ASSERT(C.WritePNG(surface,S.ADR(path))=0);
 C.Destroy(cr); C.SurfaceDestroy(surface);
 DevCompilerLog.String("Native Cairo/Pango raster drawing and pixel verification passed"); DevCompilerLog.Ln
END Run;
END NativePangoDrawing.
