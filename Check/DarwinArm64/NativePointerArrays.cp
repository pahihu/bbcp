MODULE NativePointerArrays;
IMPORT Kernel, Log:=DevCompilerLog;
TYPE Cell = RECORD value: INTEGER END;
VAR count: INTEGER;
PROCEDURE Inspect(IN a: ARRAY OF POINTER TO Cell);
BEGIN
    ASSERT(LEN(a)=2); Kernel.Collect;
    ASSERT((a[0]#NIL)&(a[0].value=42)&(a[1]=NIL)); INC(count)
END Inspect;
PROCEDURE Change(VAR a: ARRAY OF POINTER TO Cell);
BEGIN
    ASSERT(LEN(a)=2); a[1]:=a[0]; Kernel.Collect;
    ASSERT(a[1].value=42); INC(count)
END Change;
PROCEDURE Snapshot(a: ARRAY OF POINTER TO Cell);
BEGIN
    ASSERT(LEN(a)=2); a[0]:=NIL; Kernel.Collect;
    ASSERT((a[0]=NIL)&(a[1].value=42)); INC(count)
END Snapshot;
PROCEDURE Run*;
VAR a: ARRAY 2 OF POINTER TO Cell;
BEGIN
    count:=0; NEW(a[0]); a[0].value:=42; a[1]:=NIL;
    Inspect(a); Change(a); Snapshot(a);
    ASSERT((count=3)&(a[0]#NIL)&(a[0]=a[1])&(a[0].value=42));
    Log.String("Equivalent anonymous pointer arrays: IN, VAR, value snapshot and GC OK"); Log.Ln
END Run;
END NativePointerArrays.
