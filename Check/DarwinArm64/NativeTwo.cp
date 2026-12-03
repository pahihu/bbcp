MODULE NativeTwo;
IMPORT NativeOne;
TYPE D* = RECORD (NativeOne.R) y*: INTEGER END;
VAR d: D;
PROCEDURE Main*(): INTEGER;
BEGIN NativeOne.Set(NativeOne.r,2); NativeOne.Set(d,2); ASSERT(d.x=2); RETURN NativeOne.Add(5)+NativeOne.r.x END Main;
END NativeTwo.
