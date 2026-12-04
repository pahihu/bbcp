MODULE NativeFoundation;
IMPORT Kernel, Dates, Fonts, Ports, Log, DevCompilerLog;
TYPE Font = POINTER TO RECORD (Fonts.Font) END;
     Frame = POINTER TO RECORD (Ports.Frame) END;
PROCEDURE (f: Font) GetBounds(OUT asc,dsc,w: INTEGER);
BEGIN asc:=10; dsc:=3; w:=6 END GetBounds;
PROCEDURE (f: Font) StringWidth(IN s: ARRAY OF CHAR): INTEGER;
BEGIN RETURN LEN(s$)*6 END StringWidth;
PROCEDURE (f: Font) SStringWidth(IN s: ARRAY OF SHORTCHAR): INTEGER;
BEGIN RETURN LEN(s$)*6 END SStringWidth;
PROCEDURE (f: Font) IsAlien(): BOOLEAN;
BEGIN RETURN FALSE END IsAlien;
PROCEDURE Run*;
 VAR d,e: Dates.Date; t: Dates.Time; f: Font; base: Fonts.Font; face: Fonts.Typeface; a,b,c: INTEGER; frame: Frame;
BEGIN
 d.year:=2024; d.month:=2; d.day:=29; ASSERT(Dates.ValidDate(d));
 Dates.DayToDate(Dates.Day(d),e);
 ASSERT((e.year=2024)&(e.month=2)&(e.day=29)); ASSERT(Dates.DayOfWeek(e)=Dates.thursday);
 d.year:=1900; ASSERT(~Dates.ValidDate(d));
 t.hour:=23; t.minute:=59; t.second:=59; ASSERT(Dates.ValidTime(t));
 t.second:=60; ASSERT(~Dates.ValidTime(t));
 face:="Example"; NEW(f); f.Init(face,12000,{Fonts.italic},Fonts.bold); base:=f;
 ASSERT(base.typeface="Example"); ASSERT(base.size=12000); ASSERT(base.style={Fonts.italic}); ASSERT(base.weight=Fonts.bold);
 base.GetBounds(a,b,c); ASSERT((a=10)&(b=3)&(c=6)); ASSERT(base.StringWidth("hello")=30);
 Kernel.Collect; ASSERT(base.SStringWidth("test")=24);
 ASSERT(Ports.RGBColor(1,2,3)=030201H); ASSERT(Ports.background=Ports.white);
 NEW(frame); frame.ConnectTo(NIL); frame.SetOffset(10,20); ASSERT((frame.gx=10)&(frame.gy=20));
 ASSERT(~Log.Guard(f)); Log.String("no hook installed");
 DevCompilerLog.String("Original BlackBox foundation passed"); DevCompilerLog.Ln
END Run;
END NativeFoundation.
