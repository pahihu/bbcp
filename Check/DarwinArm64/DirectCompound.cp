MODULE DirectCompound;
TYPE Pair = RECORD x,y: INTEGER END;
  Vector = ARRAY 4 OF Pair;
VAR g: Vector; counter: INTEGER;
PROCEDURE Change(VAR n: INTEGER);
BEGIN INC(n,3) END Change;
PROCEDURE Copy(VAR dest, source: Vector);
BEGIN dest := source END Copy;
PROCEDURE Outer(x: INTEGER): INTEGER;
VAR y: INTEGER;
  PROCEDURE Add(n: INTEGER): INTEGER;
    PROCEDURE Deep(): INTEGER;
    BEGIN RETURN x+y+n END Deep;
  BEGIN IF n=0 THEN RETURN Deep() ELSE RETURN Add(n-1)+1 END END Add;
BEGIN y:=30; RETURN Add(4) END Outer;
PROCEDURE Main* (): INTEGER;
VAR a,b: Vector; i: INTEGER;
BEGIN
  ASSERT(counter=0); ASSERT(a[0].x=0);
  i:=2; a[i].x:=g[1].y; Change(a[i].x);
  ASSERT(a[i].x=37); Copy(b,a); Copy(b,b);
  a[0]:=b[i]; ASSERT(a[0].x=37);
  counter:=Outer(3); ASSERT(counter=37);
  RETURN a[0].x
END Main;
BEGIN g[1].y:=34
CLOSE ASSERT(counter=37); counter:=0
END DirectCompound.
