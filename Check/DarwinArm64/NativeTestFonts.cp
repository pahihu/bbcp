MODULE NativeTestFonts;
(* Deterministic font-directory fixture for headless text model tests.
   Not a production font implementation. *)
IMPORT Fonts, Dialog, Meta;
TYPE Font = POINTER TO RECORD (Fonts.Font) END;
     Directory = POINTER TO RECORD (Fonts.Directory) END;
     CallHook = POINTER TO RECORD (Dialog.CallHook) END;
VAR default: Font;
PROCEDURE (f: Font) GetBounds*(OUT asc,dsc,w: INTEGER);
BEGIN asc:=f.size*3 DIV 4; dsc:=f.size DIV 4; w:=f.size DIV 2 END GetBounds;
PROCEDURE (f: Font) StringWidth*(IN s: ARRAY OF CHAR): INTEGER;
BEGIN RETURN LEN(s$)*(f.size DIV 2) END StringWidth;
PROCEDURE (f: Font) SStringWidth*(IN s: ARRAY OF SHORTCHAR): INTEGER;
BEGIN RETURN LEN(s$)*(f.size DIV 2) END SStringWidth;
PROCEDURE (f: Font) IsAlien*(): BOOLEAN;
BEGIN RETURN FALSE END IsAlien;
PROCEDURE (d: Directory) Default*(): Fonts.Font;
BEGIN RETURN default END Default;
PROCEDURE (d: Directory) This*(face: Fonts.Typeface; size: INTEGER; style: SET; weight: INTEGER): Fonts.Font;
 VAR f: Font;
BEGIN
 IF (face=default.typeface)&(size=default.size)&(style=default.style)&(weight=default.weight) THEN RETURN default END;
 NEW(f); f.Init(face,size,style,weight); RETURN f
END This;
PROCEDURE (d: Directory) TypefaceList*(): Fonts.TypefaceInfo;
 VAR p: Fonts.TypefaceInfo;
BEGIN NEW(p); p.typeface:=default.typeface; RETURN p END TypefaceList;
PROCEDURE (h: CallHook) Call*(IN proc, errorMsg: ARRAY OF CHAR; VAR res: INTEGER);
 VAR i: Meta.Item; ok: BOOLEAN;
BEGIN
 Meta.LookupPath(proc,i); ASSERT(i.Valid()); i.Call(ok); ASSERT(ok);
 res:=0
END Call;
PROCEDURE Install;
 VAR d: Directory; face: Fonts.Typeface; h: CallHook;
BEGIN
 NEW(default); face:="Test Mono"; default.Init(face,12*Fonts.point,{},Fonts.normal);
 NEW(d); Fonts.SetDir(d); NEW(h); Dialog.SetCallHook(h)
END Install;
BEGIN Install
END NativeTestFonts.
