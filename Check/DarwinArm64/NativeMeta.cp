MODULE NativeMeta;
IMPORT Meta, Kernel, DevCompilerLog;
TYPE Rec* = POINTER TO RECORD
  text*: ARRAY 5 OF CHAR;
  short*: ARRAY 5 OF SHORTCHAR;
  number*: INTEGER;
END;
VAR obj*: Rec; count*: INTEGER;
PROCEDURE Bump*;
BEGIN INC(count) END Bump;
PROCEDURE Run*;
 VAR m, r, f: Meta.Item; ok: BOOLEAN; x: ARRAY 8 OF CHAR;
     y: ARRAY 8 OF SHORTCHAR; bad: ARRAY 5 OF CHAR; i: INTEGER;
BEGIN
 NEW(obj); obj.number := 123;
 Meta.Lookup("NativeMeta",m); ASSERT(m.Valid());
 m.Lookup("Bump",f); ASSERT(f.Valid()); count:=0; f.Call(ok); ASSERT(ok & (count=1));
 Meta.GetItem(obj,r); ASSERT(r.Valid());
 r.Lookup("number",f); ASSERT(f.Valid()); ASSERT(f.IntVal()=123);
 f.PutIntVal(456); ASSERT(obj.number=456);
 r.Lookup("text",f);
 f.PutStringVal("abcd",ok); ASSERT(ok); ASSERT(obj.text="abcd");
 f.GetStringVal(x,ok); ASSERT(ok & (x="abcd"));
 f.PutStringVal("abcde",ok); ASSERT(~ok & (obj.text="abcd"));
 FOR i:=0 TO 4 DO bad[i]:="X" END;
 f.PutStringVal(bad,ok); ASSERT(~ok & (obj.text="abcd"));
 f.PutStringVal("",ok); ASSERT(ok & (obj.text=""));
 r.Lookup("short",f);
 f.PutSStringVal("abcd",ok); ASSERT(ok & (obj.short="abcd"));
 f.GetSStringVal(y,ok); ASSERT(ok & (y="abcd"));
 f.PutSStringVal("abcde",ok); ASSERT(~ok & (obj.short="abcd"));
 f.PutSStringVal("",ok); ASSERT(ok & (obj.short=""));
 obj:=NIL; Kernel.Collect;
 DevCompilerLog.String("Native Meta reflection and bounded strings passed"); DevCompilerLog.Ln
END Run;
END NativeMeta.
