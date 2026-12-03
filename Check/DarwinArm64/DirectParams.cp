MODULE DirectParams;
TYPE V = ARRAY 3 OF INTEGER; R = RECORD x,y: INTEGER END;
VAR a: V; r: R;
PROCEDURE Mutate(): INTEGER;
BEGIN a[0]:=100; RETURN 3 END Mutate;
PROCEDURE Change(v: V; q: R; n: INTEGER): INTEGER;
BEGIN v[0]:=v[0]+q.x; q.x:=0; RETURN v[0]+n END Change;
PROCEDURE Open(VAR v: ARRAY OF INTEGER): INTEGER;
BEGIN ASSERT(LEN(v)=3); v[1]:=v[0]+1; RETURN v[1] END Open;
PROCEDURE ValueOpen(v: ARRAY OF INTEGER; n: INTEGER): INTEGER;
BEGIN ASSERT(LEN(v)=3); v[0]:=v[0]+n; RETURN v[0] END ValueOpen;
PROCEDURE ForwardValue(VAR v: ARRAY OF INTEGER): INTEGER;
BEGIN RETURN ValueOpen(v,Mutate()) END ForwardValue;
PROCEDURE Forward(VAR v: ARRAY OF INTEGER): INTEGER;
  PROCEDURE Nested(): INTEGER;
  BEGIN RETURN Open(v) END Nested;
BEGIN RETURN Nested() END Forward;
PROCEDURE StackArgs(a,b,c,d,e,f,g,h: INTEGER; v: V; VAR w: ARRAY OF INTEGER): INTEGER;
BEGIN ASSERT(LEN(w)=3); RETURN a+b+c+d+e+f+g+h+v[0]+w[1] END StackArgs;
PROCEDURE Main*(): INTEGER;
BEGIN
  a[0]:=30; r.x:=4; ASSERT(Change(a,r,Mutate())=37);
  ASSERT(a[0]=100); ASSERT(r.x=4); a[0]:=30;
  ASSERT(ForwardValue(a)=33); ASSERT(a[0]=100); a[0]:=30;
  ASSERT(ValueOpen(a,7)=37); ASSERT(a[0]=30);
  ASSERT(Forward(a)=31);
  ASSERT(StackArgs(1,1,1,1,1,1,1,1,a,a)=69);
  RETURN 37
END Main;
END DirectParams.
