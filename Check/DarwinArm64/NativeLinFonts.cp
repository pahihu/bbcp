MODULE NativeLinFonts;
IMPORT Kernel, Fonts, LinFonts, StdCFrames, Log:=DevCompilerLog;
PROCEDURE Run*;
 VAR f,g: Fonts.Font; face: Fonts.Typeface;
 asc,dsc,w,sz,weight: INTEGER; style: SET; desc: ARRAY 128 OF SHORTCHAR;
BEGIN
 ASSERT(Fonts.dir#NIL);
 ASSERT(LinFonts.context#NIL); ASSERT(LinFonts.layout#NIL);
 ASSERT(LinFonts.pixel>0);
 ASSERT(StdCFrames.defaultFont#NIL);
 f:=Fonts.dir.Default(); ASSERT(f#NIL);
 f.GetBounds(asc,dsc,w); ASSERT((asc>0)&(dsc>=0)&(w>0));
 f:=Fonts.dir.This("Sans",12*Fonts.point,{Fonts.italic,Fonts.underline},Fonts.bold);
 g:=Fonts.dir.This("Sans",12*Fonts.point,{Fonts.italic,Fonts.underline},Fonts.bold);
 ASSERT(f=g);
 ASSERT(f.StringWidth("Hello")>0);
 ASSERT(f.SStringWidth("Hello")=f.StringWidth("Hello"));
 ASSERT(f.StringWidth("árvíz")>0);
 LinFonts.MakePangoString("Sans",12*Fonts.point,{Fonts.italic},Fonts.bold,desc);
 ASSERT(desc="Sans Bold Italic 12");
 LinFonts.ParsePangoString(desc,face,sz,style,weight);
 ASSERT((face="Sans")&(sz=12*Fonts.point)&(Fonts.italic IN style)&(weight=Fonts.bold));
 Kernel.Collect;
 ASSERT(f.StringWidth("Hello")>0);
 Log.String("Original LinFonts: directory, cache, ANSI/Unicode shaping, metrics and Pango strings OK"); Log.Ln
END Run;
END NativeLinFonts.
