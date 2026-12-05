MODULE DarwinHostFonts;
(* PangoCairo font directory for the original BlackBox text subsystem.
   Coordinates are canonical BlackBox units, independent of the screen DPI.
   No GTK widget or foreign pointer is stored in the CP heap as a managed reference. *)
IMPORT S:=SYSTEM, Fonts, P:=DarwinPangoNative, C:=DarwinPangoCairoNative,
 G:=DarwinGLibNative, O:=DarwinGObjectNative, Strings;
TYPE
 Font* = POINTER TO RECORD (Fonts.Font)
   next: Font; desc: S.ADDRESS; asc,dsc,w: INTEGER; alien: BOOLEAN
 END;
 Directory = POINTER TO RECORD (Fonts.Directory) END;
 Wide = POINTER TO ARRAY OF CHAR;
(* Preserve Font reference identity for Attributes.Equals. A process-
   lifetime cache is used until Kernel.Identifier.typ is LP64-safe. *)
VAR context,map: S.ADDRESS; cache,default: Font; families: Fonts.TypefaceInfo;
    directory: Directory;

PROCEDURE Units*(n: INTEGER): INTEGER;
BEGIN RETURN SHORT((LONG(n)*Fonts.point+P.scale DIV 2) DIV P.scale) END Units;

PROCEDURE UTF8(IN s: ARRAY OF CHAR): S.ADDRESS;
 VAR p: S.ADDRESS; n,i: INTEGER; ch: CHAR; safe: Wide;
BEGIN
 n:=LEN(s$); p:=G.Utf16ToUtf8(S.ADR(s[0]),n,0,0,0);
 IF p=0 THEN
  (* The text model stores 16-bit code units. Preserve valid pairs and
     display malformed isolated surrogates as replacement glyphs; the
     underlying model and serialized text remain unchanged. *)
  NEW(safe,n+1); i:=0;
  WHILE i<n DO
   ch:=s[i];
   IF (ch>=0D800X)&(ch<=0DBFFX) THEN
    IF (i+1<n)&(s[i+1]>=0DC00X)&(s[i+1]<=0DFFFX) THEN
     safe[i]:=ch; INC(i); safe[i]:=s[i]
    ELSE safe[i]:=0FFFDX
    END
   ELSIF (ch>=0DC00X)&(ch<=0DFFFX) THEN safe[i]:=0FFFDX
   ELSE safe[i]:=ch
   END;
   INC(i)
  END;
  safe[n]:=0X; p:=G.Utf16ToUtf8(S.ADR(safe[0]),n,0,0,0)
 END;
 ASSERT(p#0,20); RETURN p
END UTF8;

PROCEDURE Same(IN a,b: ARRAY OF CHAR): BOOLEAN;
 VAR i: INTEGER;
BEGIN
 i:=0;
 WHILE (i<LEN(a))&(i<LEN(b))&(a[i]#0X)&(b[i]#0X) DO
  IF Strings.Lower(a[i])#Strings.Lower(b[i]) THEN RETURN FALSE END;
  INC(i)
 END;
 RETURN (i<LEN(a))&(i<LEN(b))&(a[i]=0X)&(b[i]=0X)
END Same;

PROCEDURE Listed(IN face: Fonts.Typeface): BOOLEAN;
 VAR p: Fonts.TypefaceInfo;
BEGIN
 IF (face=Fonts.default) OR Same(face,"Sans") OR Same(face,"Serif") OR Same(face,"Monospace") THEN RETURN TRUE END;
 p:=families;
 WHILE p#NIL DO IF Same(p.typeface,face) THEN RETURN TRUE END; p:=p.next END;
 RETURN FALSE
END Listed;

PROCEDURE ReadFamilies;
 VAR list,family,name,wide: S.ADDRESS; n,i,j: INTEGER; len: LONGINT;
     p: Fonts.TypefaceInfo; ch: CHAR;
BEGIN
 list:=0; n:=0; P.ListFamilies(map,S.ADR(list),S.ADR(n)); ASSERT(n>=0);
 FOR i:=0 TO n-1 DO
  S.GET(list+8L*i,family); name:=P.FamilyName(family);
  IF name#0 THEN
   len:=0; wide:=G.Utf8ToUtf16(name,-1,0,S.ADR(len),0);
   IF wide#0 THEN
    IF (len>0)&(len<SIZE(Fonts.Typeface) DIV SIZE(CHAR)) THEN
     NEW(p);
     FOR j:=0 TO SHORT(len)-1 DO S.GET(wide+2L*j,ch); p.typeface[j]:=ch END;
     p.typeface[SHORT(len)]:=0X; p.next:=families; families:=p
    END;
    G.Free(wide)
   END
  END
 END;
 G.Free(list)
END ReadFamilies;

PROCEDURE NewFont(face: Fonts.Typeface; size: INTEGER; style: SET; weight: INTEGER): Font;
 VAR f: Font; alias: Fonts.Typeface; name,m: S.ADDRESS; psize: LONGINT;
BEGIN
 ASSERT(size>0,20); ASSERT((weight>0)&(weight<=1000),21);
 psize:=(LONG(size)*P.scale+Fonts.point DIV 2) DIV Fonts.point;
 ASSERT((psize>0)&(psize<=MAX(INTEGER)),22);
 NEW(f); f.Init(face,size,style,weight);
 f.alien:=~Listed(face);
 IF f.alien OR (face=Fonts.default) THEN alias:="Sans" ELSE alias:=face END;
 f.desc:=P.DescriptionNew(); ASSERT(f.desc#0);
 name:=UTF8(alias); P.SetFamily(f.desc,name); G.Free(name);
 P.SetSize(f.desc,SHORT(psize)); P.SetWeight(f.desc,weight);
 IF Fonts.italic IN style THEN P.SetStyle(f.desc,P.italic) ELSE P.SetStyle(f.desc,P.normal) END;
 m:=P.Metrics(context,f.desc,0); ASSERT(m#0);
 f.asc:=Units(P.Ascent(m)); f.dsc:=Units(P.Descent(m)); f.w:=Units(P.CharWidth(m)); P.MetricsUnref(m);
 f.next:=cache; cache:=f; RETURN f
END NewFont;

PROCEDURE (f: Font) FINALIZE-;
BEGIN
 IF f.desc#0 THEN P.DescriptionFree(f.desc); f.desc:=0 END
END FINALIZE;

PROCEDURE (f: Font) GetBounds*(OUT asc,dsc,w: INTEGER);
BEGIN asc:=f.asc; dsc:=f.dsc; w:=f.w END GetBounds;

(* The returned layout is owned by the caller; release with GObject.Unref.
   Pango holds its own text, font description and attribute references. *)
PROCEDURE NewLayout*(font: Fonts.Font; IN s: ARRAY OF CHAR): S.ADDRESS;
 VAR f: Font; layout,text,attrs: S.ADDRESS;
BEGIN
 ASSERT(context#0); f:=font(Font); ASSERT(f.desc#0);
 text:=UTF8(s); layout:=P.LayoutNew(context); ASSERT(layout#0);
 P.LayoutSetSingleParagraph(layout,1); P.LayoutSetFont(layout,f.desc);
 P.LayoutSetText(layout,text,-1); G.Free(text);
 IF (Fonts.underline IN f.style) OR (Fonts.strikeout IN f.style) THEN
  attrs:=P.AttrListNew(); ASSERT(attrs#0);
  IF Fonts.underline IN f.style THEN P.AttrListInsert(attrs,P.AttrUnderline(1)) END;
  IF Fonts.strikeout IN f.style THEN P.AttrListInsert(attrs,P.AttrStrikeout(1)) END;
  P.LayoutSetAttributes(layout,attrs); P.AttrListUnref(attrs)
 END;
 RETURN layout
END NewLayout;

(* Match UTF8's surrogate replacement policy. CP indices count UTF-16
   units; Pango indices count bytes, trailing counts Unicode scalars. *)
PROCEDURE Scalar(IN s: ARRAY OF CHAR; i,n: INTEGER; OUT chars,bytes: INTEGER);
 VAR c: CHAR;
BEGIN
 c:=s[i]; chars:=1;
 IF (c>=0D800X)&(c<=0DBFFX)&(i+1<n)&(s[i+1]>=0DC00X)&(s[i+1]<=0DFFFX) THEN
  chars:=2; bytes:=4
 ELSIF c<080X THEN bytes:=1
 ELSIF c<0800X THEN bytes:=2
 ELSE bytes:=3
 END
END Scalar;

PROCEDURE ByteIndex(IN s: ARRAY OF CHAR; index: INTEGER): INTEGER;
 VAR i,n,ch,b,off: INTEGER;
BEGIN
 n:=LEN(s$); ASSERT((index>=0)&(index<=n)); i:=0; off:=0;
 WHILE i<index DO
  Scalar(s,i,n,ch,b);
  IF i+ch>index THEN RETURN off END;
  INC(i,ch); INC(off,b)
 END;
 RETURN off
END ByteIndex;

PROCEDURE WideIndex(IN s: ARRAY OF CHAR; index,trailing: INTEGER): INTEGER;
 VAR i,n,ch,b,off: INTEGER;
BEGIN
 n:=LEN(s$); i:=0; off:=0;
 WHILE (i<n)&(off<index) DO Scalar(s,i,n,ch,b); INC(i,ch); INC(off,b) END;
 WHILE (i<n)&(trailing>0) DO Scalar(s,i,n,ch,b); INC(i,ch); DEC(trailing) END;
 RETURN i
END WideIndex;

(* Positions in the same point-device grid used by the Cairo rider. *)
PROCEDURE CursorPoint*(font: Fonts.Font; IN s: ARRAY OF CHAR; index: INTEGER): INTEGER;
 VAR layout: S.ADDRESS; rect: ARRAY 4 OF INTEGER;
BEGIN
 layout:=NewLayout(font,s); P.LayoutCursorPos(layout,ByteIndex(s,index),S.ADR(rect),0);
 O.Unref(layout); RETURN (rect[0]+P.scale DIV 2) DIV P.scale
END CursorPoint;

PROCEDURE HitPoint*(font: Fonts.Font; IN s: ARRAY OF CHAR; x: INTEGER): INTEGER;
 VAR layout: S.ADDRESS; index,trailing,inside: INTEGER; px: LONGINT;
BEGIN
 layout:=NewLayout(font,s); px:=LONG(x)*P.scale;
 px:=MAX(LONG(MIN(INTEGER)),MIN(LONG(MAX(INTEGER)),px));
 inside:=P.LayoutXYIndex(layout,SHORT(px),0,S.ADR(index),S.ADR(trailing));
 O.Unref(layout); RETURN WideIndex(s,index,trailing)
END HitPoint;

PROCEDURE (f: Font) StringWidth*(IN s: ARRAY OF CHAR): INTEGER;
 VAR layout: S.ADDRESS; w,h: INTEGER;
BEGIN
 layout:=NewLayout(f,s); P.LayoutGetSize(layout,S.ADR(w),S.ADR(h)); O.Unref(layout);
 RETURN Units(w)
END StringWidth;

PROCEDURE (f: Font) SStringWidth*(IN s: ARRAY OF SHORTCHAR): INTEGER;
 VAR wide: Wide; i,n: INTEGER;
BEGIN
 n:=LEN(s$); NEW(wide,n+1);
 FOR i:=0 TO n-1 DO wide[i]:=s[i] END;
 wide[n]:=0X; RETURN f.StringWidth(wide^)
END SStringWidth;

PROCEDURE (f: Font) IsAlien*(): BOOLEAN;
BEGIN RETURN f.alien END IsAlien;

PROCEDURE (d: Directory) Default*(): Fonts.Font;
BEGIN RETURN default END Default;

PROCEDURE (d: Directory) This*(face: Fonts.Typeface; size: INTEGER; style: SET; weight: INTEGER): Fonts.Font;
 VAR f: Font;
BEGIN
 ASSERT(size>0,20); IF face="" THEN RETURN default END;
 style:=style*{Fonts.italic,Fonts.underline,Fonts.strikeout};
 f:=cache;
 WHILE f#NIL DO
  IF (f.typeface=face)&(f.size=size)&(f.style=style)&(f.weight=weight) THEN RETURN f END;
  f:=f.next
 END;
 RETURN NewFont(face,size,style,weight)
END This;

PROCEDURE (d: Directory) TypefaceList*(): Fonts.TypefaceInfo;
 VAR p,q,head: Fonts.TypefaceInfo;
BEGIN
 (* Return a copy; callers are allowed to manipulate their list. *)
 p:=families; head:=NIL;
 WHILE p#NIL DO NEW(q); q.typeface:=p.typeface; q.next:=head; head:=q; p:=p.next END;
 RETURN head
END TypefaceList;

PROCEDURE Init;
 VAR face: Fonts.Typeface;
BEGIN
 map:=C.DefaultMap(); ASSERT(map#0); context:=P.CreateContext(map); ASSERT(context#0);
 C.SetResolution(context,72.0); ReadFamilies;
 face:=Fonts.default; default:=NewFont(face,12*Fonts.point,{},Fonts.normal);
 NEW(directory); Fonts.SetDir(directory)
END Init;
BEGIN Init
CLOSE
 (* map is borrowed; context is owned. Font descriptions are finalized
    independently, including from Kernel.Quit after this terminator. *)
 IF context#0 THEN O.Unref(context); context:=0 END;
 cache:=NIL; default:=NIL; families:=NIL; directory:=NIL
END DarwinHostFonts.
