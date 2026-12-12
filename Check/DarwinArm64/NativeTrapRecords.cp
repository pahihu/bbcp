MODULE NativeTrapRecords;
IMPORT S := SYSTEM, Kernel, Log := DevCompilerLog;

TYPE Base = EXTENSIBLE RECORD number: INTEGER END;
 Detail = RECORD (Base) flag: BOOLEAN; items: ARRAY 2 OF INTEGER END;

VAR outside: Detail; reported: BOOLEAN;

PROCEDURE Fault(input: Detail; VAR shared, external: Detail; VAR baseOnly: Base);
 VAR local: Detail;
BEGIN
 local.number := 7; local.flag := TRUE;
 input.number := 23; shared.number := 42;
 ASSERT((baseOnly.number = 42) & (external.number = 9));
 HALT(77)
END Fault;

PROCEDURE CheckRecord(index: INTEGER; IN name: ARRAY OF SHORTCHAR; VAR found: SET);
 VAR fields: ARRAY 2 OF Kernel.TrapField; first: ARRAY 1 OF Kernel.TrapField;
     count: INTEGER; more: BOOLEAN;
BEGIN
 count := Kernel.GetTrapRecord(0, index, fields, more);
 ASSERT(~more);
 ASSERT((fields[0].name = "number") & (fields[0].form = 6X));
 IF name = "baseOnly" THEN
  ASSERT((count = 1) & fields[0].available & (fields[0].value = 42));
  INCL(found, 0)
 ELSE
  ASSERT((count = 2) & (fields[1].name = "flag") & (fields[1].form = 1X));
  IF name = "external" THEN
   ASSERT(~fields[0].available & ~fields[1].available); INCL(found, 1)
  ELSE
   ASSERT(fields[0].available & fields[1].available & (fields[1].value = 1));
   IF name = "input" THEN
    ASSERT(fields[0].value = 23); INCL(found, 2)
   ELSIF name = "local" THEN
    ASSERT(fields[0].value = 7); INCL(found, 3);
    ASSERT(Kernel.GetTrapRecord(0, index, first, more) = 1);
    ASSERT(more & (first[0].name = "number") & first[0].available & (first[0].value = 7))
   ELSIF name = "shared" THEN
    ASSERT(fields[0].value = 42); INCL(found, 4)
   END
  END
 END
END CheckRecord;

PROCEDURE Report;
 VAR index, status: INTEGER; name: Kernel.Utf8Name; form: SHORTCHAR; value: LONGINT; found: SET;
BEGIN
 ASSERT(Kernel.err = 77);
 index := 0; found := {};
 status := Kernel.GetTrapLocal(0, index, name, form, value);
 WHILE status # 0 DO
  ASSERT((status = 1) & (form = 11X));
  CheckRecord(index, name, found);
  INC(index); status := Kernel.GetTrapLocal(0, index, name, form, value)
 END;
 reported := found = {0..4}
END Report;

PROCEDURE Entry(a, b, c: S.ADDRESS);
 VAR source: Detail;
BEGIN
 outside.number := 9; source.number := 2; source.flag := TRUE;
 Fault(source, source, outside, source)
END Entry;

PROCEDURE Run*;
 VAR fields: ARRAY 2 OF Kernel.TrapField; more: BOOLEAN;
BEGIN
 Kernel.InstallTrapViewer(Report);
 Kernel.Try(Entry, 0, 0, 0);
 Kernel.InstallTrapViewer(NIL);
 ASSERT(reported);
 ASSERT(Kernel.GetTrapRecord(0, 0, fields, more) = -1);
 Log.String("Trap records: inherited scalar fields, value and VAR parameters, and unavailable external storage OK"); Log.Ln
END Run;

END NativeTrapRecords.
