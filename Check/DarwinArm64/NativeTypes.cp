MODULE NativeTypes;
TYPE Q* = POINTER TO RECORD z: INTEGER END;
 Base* = EXTENSIBLE RECORD x*: INTEGER; link: Q END;
 Derived* = RECORD (Base) y*: INTEGER END;
 P* = POINTER TO Derived;
 A* = POINTER TO ARRAY OF INTEGER;
 F* = POINTER TO ARRAY 3 OF INTEGER;
VAR p*: P; obj: Derived; a*: A; f*: F;
PROCEDURE IsDerived(VAR b: Base): BOOLEAN;
BEGIN RETURN b IS Derived END IsDerived;
PROCEDURE Forward(VAR b: Base): BOOLEAN;
BEGIN RETURN IsDerived(b) END Forward;
PROCEDURE Mutate(): INTEGER;
VAR q: P;
BEGIN p:=NIL; NEW(q); RETURN 31 END Mutate;
PROCEDURE Main*(): INTEGER;
BEGIN
 ASSERT(Forward(obj)); NEW(p); NEW(a,3); NEW(f);
 IF (p#NIL) & (a#NIL) & (f#NIL) THEN
   p.x:=30; ASSERT(Forward(p^)); a[1]:=4; f[2]:=3;
   ASSERT(LEN(a^)=3); RETURN p.x+a[1]+f[2]
 END;
 RETURN 0
END Main;
PROCEDURE Root*(): INTEGER;
BEGIN
 NEW(p);
 IF p=NIL THEN RETURN 0 END;
 p.y:=Mutate(); ASSERT(p=NIL); RETURN 37
END Root;
END NativeTypes.
