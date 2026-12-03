MODULE DirectRoots;
TYPE
  P = POINTER TO RECORD value: INTEGER END;
  Base = EXTENSIBLE RECORD p: P; i: INTEGER END;
  Derived = RECORD (Base) q: P END;
  Matrix = ARRAY 2, 3 OF P;
VAR
  a: P;
  b: Derived;
  c: Matrix;
  d: INTEGER;
PROCEDURE Main* (): INTEGER;
BEGIN ASSERT(a=NIL); ASSERT(b.p=NIL); ASSERT(b.q=NIL);
  ASSERT(c[1,2]=NIL); RETURN 37
END Main;
END DirectRoots.
