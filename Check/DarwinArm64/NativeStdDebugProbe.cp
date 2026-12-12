MODULE NativeStdDebugProbe;
IMPORT SYSTEM, Kernel, Strings, TextModels;

TYPE Payload = POINTER TO RECORD value: INTEGER END;
 SampleBase = EXTENSIBLE RECORD count: INTEGER END;
 Sample = RECORD (SampleBase) ready: BOOLEAN END;

VAR outside: INTEGER;

PROCEDURE Leaf(input: INTEGER; VAR indirect, external: INTEGER; VAR raw: SYSTEM.PTR);
 VAR flag: BOOLEAN; ratio: SHORTREAL; small: BYTE; wide: LONGINT; tag: CHAR;
     payload: Payload; anything: ANYPTR; action: PROCEDURE;
     preview: ARRAY 10 OF INTEGER; sample: Sample;
BEGIN
 flag := TRUE; ratio := 1.25; small := -21; wide := 100000002L; tag := 03A9X;
 NEW(payload); anything := payload; action := NIL;
 preview[0] := 3; preview[1] := -4; preview[2] := 5;
 sample.count := 18; sample.ready := TRUE;
 raw := SYSTEM.VAL(SYSTEM.PTR, 123456789ABCL);
 INC(indirect, 5);
 HALT(77)
END Leaf;

PROCEDURE Middle(VAR caller: INTEGER; VAR raw: SYSTEM.PTR);
BEGIN
 outside := 4321;
 Leaf(-123456, caller, outside, raw)
END Middle;

PROCEDURE Entry(a, b, c: SYSTEM.ADDRESS);
 VAR caller: INTEGER; raw: SYSTEM.PTR;
BEGIN
 caller := -9876; raw := NIL;
 Middle(caller, raw)
END Entry;

PROCEDURE Trigger*;
BEGIN
 Kernel.Try(Entry, 0, 0, 0)
END Trigger;

PROCEDURE CheckText*(t: TextModels.Model; values: BOOLEAN);
 VAR reader: TextModels.Reader; text: ARRAY 2048 OF CHAR; i, n, pos, next, middle, entry, match, address: INTEGER;
     loader: Kernel.Module;
BEGIN
 reader := t.NewReader(NIL); reader.SetPos(0); n := t.Length();
 ASSERT((n > 0) & (n < LEN(text)));
 FOR i := 0 TO n - 1 DO reader.ReadChar(text[i]) END;
 text[n] := 0X;
 Strings.Find(text, "77", 0, pos); ASSERT(pos >= 0);
 Strings.Find(text, "0: NativeStdDebugProbe.Leaf [@=824]", pos, next); ASSERT(next > pos);
 pos := next;
 Strings.Find(text, "1: NativeStdDebugProbe.Middle [@=929]", pos, middle); ASSERT(middle > pos);
 Strings.Find(text, "2: NativeStdDebugProbe.Entry [@=1096]", middle, entry); ASSERT(entry > middle);
 IF values THEN
  Strings.Find(text, "flag = TRUE", pos, match); ASSERT((match > pos) & (match < middle));
  Strings.Find(text, "indirect = -9871", pos, match); ASSERT((match > pos) & (match < middle));
  Strings.Find(text, "external = <unavailable>", pos, match); ASSERT((match > pos) & (match < middle));
  Strings.Find(text, "input = -123456", pos, match); ASSERT((match > pos) & (match < middle));
  Strings.Find(text, "ratio = 1.25", pos, match); ASSERT((match > pos) & (match < middle));
  Strings.Find(text, "small = -21", pos, match); ASSERT((match > pos) & (match < middle));
  Strings.Find(text, "tag = U+03A9", pos, match); ASSERT((match > pos) & (match < middle));
  Strings.Find(text, "wide = 4294967298", pos, match); ASSERT((match > pos) & (match < middle));
  Strings.Find(text, "action = NIL", pos, match); ASSERT((match > pos) & (match < middle));
  Strings.Find(text, "anything = ", pos, match); ASSERT((match > pos) & (match < middle));
  ASSERT((text[match + 11] >= "0") & (text[match + 11] <= "9"));
  loader := Kernel.ThisLoadedMod("StdLoader");
  IF (loader # NIL) & (Kernel.ThisObject(loader, "SupportsPackedDebugRefs") # NIL) THEN
   address := match + 11;
   Strings.Find(text, "payload = ", pos, match); ASSERT((match > pos) & (match < middle));
   INC(match, 10);
   WHILE text[address] # "H" DO
    ASSERT((address < middle) & (text[match] = text[address]));
    INC(match); INC(address)
   END;
   ASSERT(text[match] = "H");
   Strings.Find(text, "preview = [3, -4, 5, 0, 0, 0, 0, 0, ...]", pos, match);
   ASSERT((match > pos) & (match < middle));
   Strings.Find(text, "sample = {count = 18, ready = TRUE}", pos, match);
   ASSERT((match > pos) & (match < middle))
  END;
  Strings.Find(text, "raw = 123456789ABCH", pos, match); ASSERT((match > pos) & (match < middle));
  Strings.Find(text, "caller = -9871", middle, match); ASSERT((match > middle) & (match < entry));
  Strings.Find(text, "caller = -9871", entry, match); ASSERT(match > entry)
 END
END CheckText;

END NativeStdDebugProbe.
