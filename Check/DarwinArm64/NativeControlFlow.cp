MODULE NativeControlFlow;
IMPORT Log := DevCompilerLog;
TYPE Ptr = POINTER TO RECORD value: INTEGER END;
VAR calls: INTEGER;
PROCEDURE Check(): BOOLEAN;
BEGIN INC(calls); RETURN TRUE END Check;
PROCEDURE Limit(): INTEGER;
BEGIN INC(calls); RETURN 10 END Limit;
PROCEDURE ShortCircuit*;
VAR p: Ptr; b: BOOLEAN;
BEGIN
 calls:=0;
 b:=FALSE & Check(); ASSERT(~b); ASSERT(calls=0);
 b:=TRUE OR Check(); ASSERT(b); ASSERT(calls=0);
 b:=TRUE & Check(); ASSERT(b); ASSERT(calls=1);
 b:=FALSE OR Check(); ASSERT(b); ASSERT(calls=2);
 p:=NIL;
 ASSERT(~((p#NIL) & (p.value=42)));
 ASSERT((p=NIL) OR (p.value=42));
 NEW(p); p.value:=42; ASSERT((p#NIL) & (p.value=42));
 Log.String("Short-circuit evaluation OK"); Log.Ln
END ShortCircuit;
PROCEDURE ForLoops*;
VAR i,sum,count: INTEGER;
BEGIN
 sum:=0; FOR i:=1 TO 10 DO INC(sum,i) END; ASSERT(sum=55);
 sum:=0; FOR i:=10 TO 1 BY -1 DO INC(sum,i) END; ASSERT(sum=55);
 sum:=0; FOR i:=-10 TO 10 BY 2 DO INC(sum,i) END; ASSERT(sum=0);
 sum:=0; FOR i:=10 TO 0 BY -3 DO INC(sum,i) END; ASSERT(sum=22);
 count:=0; FOR i:=10 TO 1 DO INC(count) END;
 FOR i:=1 TO 10 BY -1 DO INC(count) END; ASSERT(count=0);
 calls:=0; FOR i:=1 TO Limit() DO INC(count) END;
 ASSERT(count=10); ASSERT(calls=1);
 Log.String("FOR loops OK"); Log.Ln
END ForLoops;
PROCEDURE WhileRepeat*;
VAR i,sum: INTEGER;
BEGIN
 i:=0; sum:=0;
 WHILE i<10 DO INC(i); INC(sum,i) END;
 ASSERT((i=10) & (sum=55));
 WHILE i<0 DO HALT(90) END;
 REPEAT DEC(i); DEC(sum,i) UNTIL i=0;
 ASSERT(sum=10);
 REPEAT INC(i) UNTIL i>=0;
 ASSERT(i=1);
 LOOP INC(i); IF i=5 THEN EXIT END END;
 ASSERT(i=5);
 Log.String("WHILE, REPEAT and LOOP OK"); Log.Ln
END WhileRepeat;
PROCEDURE Run*;
BEGIN ShortCircuit; ForLoops; WhileRepeat END Run;
END NativeControlFlow.
