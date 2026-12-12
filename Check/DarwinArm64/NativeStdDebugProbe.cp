MODULE NativeStdDebugProbe;
IMPORT SYSTEM, Kernel, Strings, TextModels;

PROCEDURE Leaf;
BEGIN
 HALT(77)
END Leaf;

PROCEDURE Middle;
BEGIN
 Leaf
END Middle;

PROCEDURE Entry(a, b, c: SYSTEM.ADDRESS);
BEGIN
 Middle
END Entry;

PROCEDURE Trigger*;
BEGIN
 Kernel.Try(Entry, 0, 0, 0)
END Trigger;

PROCEDURE CheckText*(t: TextModels.Model);
 VAR reader: TextModels.Reader; text: ARRAY 2048 OF CHAR; i, n, pos, next: INTEGER;
BEGIN
 reader := t.NewReader(NIL); reader.SetPos(0); n := t.Length();
 ASSERT((n > 0) & (n < LEN(text)));
 FOR i := 0 TO n - 1 DO reader.ReadChar(text[i]) END;
 text[n] := 0X;
 Strings.Find(text, "77", 0, pos); ASSERT(pos >= 0);
 Strings.Find(text, "0: NativeStdDebugProbe.Leaf [@=96]", pos, next); ASSERT(next > pos);
 pos := next;
 Strings.Find(text, "1: NativeStdDebugProbe.Middle [@=141]", pos, next); ASSERT(next > pos);
 pos := next;
 Strings.Find(text, "2: NativeStdDebugProbe.Entry [@=208]", pos, next); ASSERT(next > pos)
END CheckText;

END NativeStdDebugProbe.
