MODULE NativePackedDebugRefs;
IMPORT S := SYSTEM, Kernel, Log := DevCompilerLog;

TYPE Payload = RECORD value: INTEGER END;
 Pointer = POINTER TO Payload;

VAR target: S.ADDRESS; payloadType: Kernel.Type; reported: BOOLEAN;

PROCEDURE Fault(VAR forwarded: Pointer);
 VAR local, absent: Pointer;
BEGIN
 local := forwarded; absent := NIL;
 ASSERT((local # absent) & (local.value = 42));
 HALT(77)
END Fault;

PROCEDURE Report;
 VAR index, status: INTEGER; name: Kernel.Utf8Name;
     form: SHORTCHAR; value: LONGINT; found: SET;
BEGIN
 ASSERT(Kernel.err = 77);
 index := 0; found := {};
 status := Kernel.GetTrapLocal(0, index, name, form, value);
 WHILE status # 0 DO
  ASSERT((status = 1) & (form = 13X));
  IF name = "absent" THEN ASSERT(value = 0); INCL(found, 0)
  ELSIF name = "forwarded" THEN ASSERT(value = target); INCL(found, 1)
  ELSIF name = "local" THEN ASSERT(value = target); INCL(found, 2)
  END;
  INC(index); status := Kernel.GetTrapLocal(0, index, name, form, value)
 END;
 reported := found = {0..2}
END Report;

PROCEDURE Entry(a, b, c: S.ADDRESS);
 VAR payload: Pointer;
BEGIN
 NEW(payload); payload.value := 42;
 target := S.VAL(S.ADDRESS, payload); payloadType := Kernel.TypeOf(payload^);
 Fault(payload)
END Entry;

PROCEDURE CheckRefs;
 VAR m: Kernel.Module; ref, site: S.ADDRESS; desc: Kernel.Type;
     name: Kernel.Utf8Name; pos, count: INTEGER; mode, form: SHORTCHAR; packed: BOOLEAN;
BEGIN
 m := Kernel.ThisLoadedMod("NativePackedDebugRefs"); ASSERT(m # NIL);
 ref := m.refs;
 REPEAT Kernel.GetRefProc(ref, pos, name) UNTIL (pos = 0) OR (name = "Fault");
 ASSERT(pos > 0);
 count := 0; packed := FALSE;
 REPEAT
  site := ref + 2;
  Kernel.GetRefVar(ref, mode, form, desc, pos, name);
  IF mode # 0X THEN
   ASSERT((form = 13X) & (desc # NIL) & (desc.base[0] = payloadType));
   IF (site - m.refs) MOD 4 # 0 THEN packed := TRUE END;
   INC(count)
  END
 UNTIL mode = 0X;
 ASSERT((count = 3) & packed)
END CheckRefs;

PROCEDURE Run*;
BEGIN
 Kernel.InstallTrapViewer(Report);
 Kernel.Try(Entry, 0, 0, 0);
 Kernel.InstallTrapViewer(NIL);
 ASSERT(reported);
 CheckRefs;
 Log.String("Tagged debug locals: packed descriptor fixups and captured pointer values OK"); Log.Ln
END Run;

END NativePackedDebugRefs.
