MODULE DarwinHostDrawing;
(* Initial Cairo drawing primitives for a future Ports.Rider. The caller
   owns the Cairo context and its point-to-device transform. *)
IMPORT S:=SYSTEM, Fonts, Ports, F:=DarwinHostFonts, P:=DarwinPangoNative,
 C:=DarwinCairoNative, PC:=DarwinPangoCairoNative, O:=DarwinGObjectNative;

PROCEDURE Points*(n: INTEGER): REAL;
BEGIN RETURN n / Fonts.point END Points;

PROCEDURE Color*(cr: S.ADDRESS; col: Ports.Color);
BEGIN
 IF col=Ports.defaultColor THEN col:=Ports.black END;
 ASSERT((col>=0)&(col<=Ports.white));
 C.SourceRGB(cr,(col MOD 256)/255,(col DIV 256 MOD 256)/255,(col DIV 65536 MOD 256)/255)
END Color;

PROCEDURE FillRect*(cr: S.ADDRESS; l,t,r,b: INTEGER; col: Ports.Color);
BEGIN
 ASSERT((l<=r)&(t<=b));
 C.Save(cr); Color(cr,col);
 C.Rectangle(cr,Points(l),Points(t),Points(r-l),Points(b-t)); C.Fill(cr);
 C.Restore(cr)
END FillRect;

PROCEDURE DrawString*(cr: S.ADDRESS; x,y: INTEGER; col: Ports.Color;
    IN s: ARRAY OF CHAR; font: Fonts.Font);
 VAR layout: S.ADDRESS; baseline: INTEGER;
BEGIN
 layout:=F.NewLayout(font,s); baseline:=P.LayoutBaseline(layout);
 C.Save(cr); Color(cr,col);
 (* BlackBox uses a baseline coordinate; Pango draws from layout top. *)
 C.MoveTo(cr,Points(x),Points(y)-baseline/P.scale);
 PC.ShowLayout(cr,layout); C.Restore(cr); O.Unref(layout)
END DrawString;

END DarwinHostDrawing.
