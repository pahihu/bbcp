MODULE NativePangoFonts;
IMPORT DarwinHostFonts, Fonts, Kernel, DevCompilerLog;
PROCEDURE Run*;
 VAR f,g,h: Fonts.Font; face: Fonts.Typeface; list,p: Fonts.TypefaceInfo;
     asc,dsc,w,wide,narrow,regular,big,n: INTEGER;
     text: ARRAY 8 OF CHAR; short: ARRAY 8 OF SHORTCHAR;
BEGIN
 f:=Fonts.dir.Default(); ASSERT(f#NIL); ASSERT(~f.IsAlien());
 f.GetBounds(asc,dsc,w); ASSERT((asc>0)&(dsc>0)&(w>0));
 ASSERT((asc+dsc>8*Fonts.point)&(asc+dsc<25*Fonts.point));
 face:="Sans"; f:=Fonts.dir.This(face,12*Fonts.point,{},Fonts.normal);
 g:=Fonts.dir.This(face,12*Fonts.point,{},Fonts.normal); ASSERT(f=g);
 ASSERT(~f.IsAlien()); wide:=f.StringWidth("WWWW"); narrow:=f.StringWidth("iiii");
 ASSERT(wide>narrow); ASSERT(narrow>0); ASSERT(f.StringWidth("")=0);
 regular:=f.StringWidth("BlackBox");
 g:=Fonts.dir.This(face,24*Fonts.point,{},Fonts.normal); big:=g.StringWidth("BlackBox");
 ASSERT((big>regular*18 DIV 10)&(big<regular*22 DIV 10));
 text:="x"; text[0]:=0E9X; short:="x"; short[0]:=0E9X;
 ASSERT(f.StringWidth(text)=f.SStringWidth(short)); ASSERT(f.StringWidth(text)>0);
 text[0]:=03A9X; ASSERT(f.StringWidth(text)>0);
 text[0]:=0D83DX; text[1]:=0DE00X; text[2]:=0X; ASSERT(f.StringWidth(text)>0);
 text[0]:=0D83DX; text[1]:=0X; w:=f.StringWidth(text);
 text[0]:=0FFFDX; ASSERT(w=f.StringWidth(text));
 g:=Fonts.dir.This(face,12*Fonts.point,{Fonts.italic,Fonts.underline,Fonts.strikeout},Fonts.bold);
 ASSERT(g#f); ASSERT(g.StringWidth("BlackBox")>0);
 face:="BBCP deliberately missing family 93215";
 h:=Fonts.dir.This(face,12*Fonts.point,{},Fonts.normal); ASSERT(h.IsAlien());
 ASSERT(h.StringWidth("fallback")>0);
 list:=Fonts.dir.TypefaceList(); p:=list; n:=0;
 WHILE p#NIL DO ASSERT(p.typeface#""); INC(n); p:=p.next END;
 ASSERT(n>0); list.typeface:=""; ASSERT(Fonts.dir.TypefaceList().typeface#"");
 Kernel.Collect; g:=Fonts.dir.This("Sans",12*Fonts.point,{},Fonts.normal); ASSERT(g=f);
 DevCompilerLog.String("Pango font family enumeration, metrics, shaping, fallback and identity passed"); DevCompilerLog.Ln
END Run;
END NativePangoFonts.
