MODULE NativeWafCompilerLimits;
IMPORT Kernel, Log := DevCompilerLog;
TYPE P = POINTER TO RECORD value: INTEGER END;
     Q = POINTER TO RECORD other: INTEGER END;
PROCEDURE Count(IN a: ARRAY OF ANYPTR): INTEGER;
VAR i,n: INTEGER;
BEGIN n := 0; FOR i := 0 TO LEN(a)-1 DO IF a[i] # NIL THEN INC(n) END END; RETURN n
END Count;
PROCEDURE Large(n: INTEGER);
VAR a: ARRAY 65536 OF CHAR; b: ARRAY 65536 OF SHORTCHAR; c: ARRAY 65536 OF BYTE;
    p: ARRAY 4 OF P; q: ARRAY 3 OF Q;
    PROCEDURE Check;
    BEGIN ASSERT(a[65535] = "Z"); ASSERT(b[65535] = "Y"); ASSERT(c[65535] = 37); ASSERT(p[0].value = n) END Check;
BEGIN
 ASSERT(a[65535] = 0X); ASSERT(b[65535] = 0X); ASSERT(c[65535] = 0);
 ASSERT(Count(p) = 0); NEW(p[0]); NEW(p[3]); p[0].value := n;
 NEW(q[1]); ASSERT(Count(q) = 1); ASSERT(Count(p) = 2);
 a[65535] := "Z"; b[65535] := "Y"; c[65535] := 37;
 Kernel.Collect; Check; ASSERT(Count(p) = 2)
END Large;
PROCEDURE Run*;
BEGIN Large(42); Large(99); Log.String("WAF compiler limits: large frame, GC and covariant IN array OK"); Log.Ln END Run;
END NativeWafCompilerLimits.
