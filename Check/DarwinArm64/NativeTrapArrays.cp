MODULE NativeTrapArrays;
IMPORT S := SYSTEM, Kernel, Log := DevCompilerLog;

TYPE Samples = ARRAY 3 OF INTEGER;
VAR outside: Samples; reported: BOOLEAN;

PROCEDURE Fault(input: Samples; VAR shared, external: Samples);
 VAR local: ARRAY 3 OF BOOLEAN;
BEGIN
 input[0] := 23; shared[0] := 42;
 local[0] := TRUE; local[1] := FALSE;
 ASSERT(external[0] = 9);
 HALT(77)
END Fault;

PROCEDURE CheckArray(index: INTEGER; IN name: ARRAY OF SHORTCHAR; VAR found: SET);
 VAR form: SHORTCHAR; values: ARRAY 2 OF LONGINT; available: SET; count: INTEGER;
BEGIN
 ASSERT(Kernel.GetTrapArray(0, index, form, values, available, count));
 ASSERT(count = 3);
 IF name = "external" THEN
  ASSERT((form = 6X) & (available = {})); INCL(found, 0)
 ELSE
  ASSERT(available = {0, 1});
  IF name = "input" THEN
   ASSERT((form = 6X) & (values[0] = 23) & (values[1] = 0FFFFFFFFL)); INCL(found, 1)
  ELSIF name = "local" THEN
   ASSERT((form = 1X) & (values[0] = 1) & (values[1] = 0)); INCL(found, 2)
  ELSIF name = "shared" THEN
   ASSERT((form = 6X) & (values[0] = 42) & (values[1] = 0FFFFFFFFL)); INCL(found, 3)
  END
 END
END CheckArray;

PROCEDURE Report;
 VAR index, status: INTEGER; name: Kernel.Utf8Name; form: SHORTCHAR; value: LONGINT; found: SET;
BEGIN
 ASSERT(Kernel.err = 77);
 index := 0; found := {};
 status := Kernel.GetTrapLocal(0, index, name, form, value);
 WHILE status # 0 DO
  ASSERT((status = 1) & (form = 12X));
  CheckArray(index, name, found);
  INC(index); status := Kernel.GetTrapLocal(0, index, name, form, value)
 END;
 reported := found = {0..3}
END Report;

PROCEDURE Entry(a, b, c: S.ADDRESS);
 VAR values: Samples;
BEGIN
 outside[0] := 9; values[0] := 7; values[1] := -1;
 Fault(values, values, outside)
END Entry;

PROCEDURE Run*;
 VAR form: SHORTCHAR; values: ARRAY 2 OF LONGINT; available: SET; count: INTEGER;
BEGIN
 Kernel.InstallTrapViewer(Report);
 Kernel.Try(Entry, 0, 0, 0);
 Kernel.InstallTrapViewer(NIL);
 ASSERT(reported);
 ASSERT(~Kernel.GetTrapArray(0, 0, form, values, available, count));
 Log.String("Trap arrays: fixed locals, value and VAR parameters, and unavailable external storage OK"); Log.Ln
END Run;

END NativeTrapArrays.
