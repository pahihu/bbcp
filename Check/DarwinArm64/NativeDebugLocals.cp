MODULE NativeDebugLocals;
IMPORT S := SYSTEM, Kernel, Log := DevCompilerLog;

VAR ownModule: Kernel.Module; completed: BOOLEAN;

PROCEDURE FindProc(IN proc: ARRAY OF SHORTCHAR; OUT ref: S.ADDRESS);
 VAR limit: INTEGER; name: Kernel.Utf8Name;
BEGIN
 ref := ownModule.refs;
 REPEAT Kernel.GetRefProc(ref, limit, name) UNTIL (limit = 0) OR (name = proc);
 ASSERT(limit > 0)
END FindProc;

PROCEDURE CheckSlot(IN proc, variable: ARRAY OF SHORTCHAR; fp, address: S.ADDRESS;
                     expectedMode, expectedForm: SHORTCHAR);
 VAR ref, slot: S.ADDRESS; offset: INTEGER; desc: Kernel.Type;
     mode, form: SHORTCHAR; name: Kernel.Utf8Name;
BEGIN
 FindProc(proc, ref);
 REPEAT Kernel.GetRefVar(ref, mode, form, desc, offset, name)
 UNTIL (mode = 0X) OR (name = variable);
 ASSERT((mode = expectedMode) & (form = expectedForm) & (desc = NIL));
 ASSERT((offset < 0) & (offset >= -32768));
 slot := fp + offset;
 IF mode = 3X THEN S.GET(slot, slot) END;
 ASSERT(slot = address)
END CheckSlot;

PROCEDURE Probe(input: INTEGER; VAR output: INTEGER; number: REAL);
 TYPE Aggregate = ARRAY 2 OF INTEGER;
      Payload = RECORD value: INTEGER END;
      Pointer = POINTER TO Payload;
 VAR fp: S.ADDRESS; wide: LONGINT; tag: CHAR; small: BYTE; compound: Aggregate;
     ref: S.ADDRESS; name: Kernel.Utf8Name; desc: Kernel.Type;
     mode, form: SHORTCHAR; offset, count, limit: INTEGER;
     tagged: Pointer; anyPtr: ANYPTR; raw: S.PTR; action: PROCEDURE;

 PROCEDURE Nested;
  VAR fp: S.ADDRESS; wide: SHORTREAL;
 BEGIN
  wide := 3.0;
  S.GETREG(5, fp);
  CheckSlot("Probe.Nested", "wide", fp, S.ADR(wide), 1X, 7X);
  ASSERT(wide = 3.0)
 END Nested;

BEGIN
 wide := 4294967298L; tag := 03A9X; small := -21; compound[0] := 17;
 NEW(tagged); anyPtr := tagged; raw := NIL; action := NIL;
 S.GETREG(5, fp);
 CheckSlot("Probe", "input", fp, S.ADR(input), 1X, 6X);
 CheckSlot("Probe", "output", fp, S.ADR(output), 3X, 6X);
 CheckSlot("Probe", "number", fp, S.ADR(number), 1X, 8X);
 CheckSlot("Probe", "wide", fp, S.ADR(wide), 1X, 0AX);
 CheckSlot("Probe", "tag", fp, S.ADR(tag), 1X, 3X);
 CheckSlot("Probe", "small", fp, S.ADR(small), 1X, 4X);
 CheckSlot("Probe", "anyPtr", fp, S.ADR(anyPtr), 1X, 0CX);
 CheckSlot("Probe", "raw", fp, S.ADR(raw), 1X, 0DX);
 CheckSlot("Probe", "action", fp, S.ADR(action), 1X, 0EX);
 CheckSlot("Probe", "desc", fp, S.ADR(desc), 1X, 0DX);
 FindProc("Probe", ref);
 count := 0;
 Kernel.GetRefVar(ref, mode, form, desc, offset, name);
 WHILE mode # 0X DO
  ASSERT(name # "compound");
  IF name # "tagged" THEN INC(count) END;
  Kernel.GetRefVar(ref, mode, form, desc, offset, name)
 END;
 ASSERT(count = 17);
 Kernel.GetRefProc(ref, limit, name);
 ASSERT((limit > 0) & (name # "Probe"));
 Nested;
 ASSERT((input = 23) & (number = 1.25) & (wide = 4294967298L) & (tag = 03A9X) & (small = -21));
 output := input + compound[0]
END Probe;

PROCEDURE Check(a, b, c: S.ADDRESS);
 VAR output: INTEGER;
BEGIN
 ownModule := Kernel.ThisMod("NativeDebugLocals"); ASSERT(ownModule # NIL);
 Probe(23, output, 1.25); ASSERT(output = 40);
 completed := TRUE
END Check;

PROCEDURE Run*;
BEGIN
 Kernel.Try(Check, 0, 0, 0);
 IF ~completed THEN Kernel.Quit(1) END;
 Log.String("Debug locals: scalar and address reference forms, live FP offsets and nested scopes OK"); Log.Ln
END Run;

END NativeDebugLocals.
