MODULE DirectSmoke;
  PROCEDURE Recurse(n: INTEGER): INTEGER;
  BEGIN
    IF n = 0 THEN RETURN 1 ELSE RETURN n * Recurse(n - 1) END
  END Recurse;
  PROCEDURE Sum(a,b,c,d,e,f,g,h,i,j: INTEGER): INTEGER;
  BEGIN RETURN a+b+c+d+e+f+g+h+i+j END Sum;
  PROCEDURE FloatSum(a,b: REAL): REAL;
  BEGIN RETURN a+b END FloatSum;
  PROCEDURE Widen(n: INTEGER): REAL;
  BEGIN RETURN n END Widen;
  PROCEDURE WidenShort(n: SHORTREAL): REAL;
  BEGIN RETURN n END WidenShort;
  PROCEDURE Danger(): INTEGER;
  BEGIN HALT(9); RETURN 0 END Danger;
  PROCEDURE PointerCheck(p: ANYPTR): BOOLEAN;
  BEGIN RETURN p=NIL END PointerCheck;
  PROCEDURE Main* (): INTEGER;
    VAR x,y: INTEGER; w: LONGINT; z: REAL; sr: SHORTREAL; ok: BOOLEAN; p: ANYPTR;
  BEGIN
    x := 3; y := Sum(1,2,3,4,5,6,7,8,9,10);
    ASSERT(y=55); ASSERT(Recurse(5)=120);
    WHILE x>0 DO DEC(x) END;
    REPEAT INC(x,2) UNTIL x=10;
    LOOP IF x>0 THEN EXIT END; HALT(9) END;
    ASSERT((((-7) DIV 3) = -3) & (((-7) MOD 3) = 2));
    ok := FALSE;
    IF ok & (Danger() = 0) THEN HALT(9) END;
    IF ~ok OR (Danger()=0) THEN ASSERT(x=10) END;
    w := 100000000L + LONG(x); ASSERT(w=10000000AL);
    z := FloatSum(1.5,2.5); ASSERT(z=4.0);
    ASSERT(ENTIER(z)=4); z := -1.5; ASSERT(ENTIER(z)=-2);
    x:=-7; z:=x; ASSERT(z=-7.0); sr:=x; z:=sr; ASSERT(z=-7.0);
    ASSERT(Widen(x)=-7.0); ASSERT(WidenShort(x)=-7.0);
    ASSERT(FloatSum(x,sr)=-14.0);
    p := NIL; ASSERT(PointerCheck(p)); RETURN 37
  END Main;
END DirectSmoke.
