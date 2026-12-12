MODULE NativeTrapViewerFrames;
IMPORT S := SYSTEM, Kernel, Log := DevCompilerLog;

TYPE
 Left = RECORD value: INTEGER END;
 RightRec = RECORD value: INTEGER END;
 Right = POINTER TO RightRec;

VAR reports: INTEGER;

PROCEDURE CheckFrame(index: INTEGER; IN name: ARRAY OF CHAR; VAR previous: INTEGER);
 VAR moduleName, procName: Kernel.Name; pos: INTEGER;
BEGIN
 ASSERT(Kernel.GetTrapFrame(index, moduleName, procName, pos) = 1);
 ASSERT((moduleName = "NativeTrapViewerFrames") & (procName = name) & (pos > previous));
 previous := pos
END CheckFrame;

PROCEDURE CheckEmpty(index, expected: INTEGER);
 VAR moduleName, procName: Kernel.Name; pos: INTEGER;
BEGIN
 moduleName := "stale"; procName := "stale"; pos := 100;
 ASSERT(Kernel.GetTrapFrame(index, moduleName, procName, pos) = expected);
 ASSERT((moduleName = "") & (procName = "") & (pos = -1))
END CheckEmpty;

PROCEDURE ViewTrap;
 VAR pos: INTEGER;
BEGIN
 pos := -1;
 CheckFrame(0, "Leaf", pos);
 CheckFrame(1, "Middle", pos);
 CheckFrame(2, "Entry", pos);
 CheckEmpty(-1, -1);
 CheckEmpty(64, 0);
 INC(reports)
END ViewTrap;

PROCEDURE Leaf;
BEGIN
 HALT(77)
END Leaf;

PROCEDURE Middle;
BEGIN
 Leaf
END Middle;

PROCEDURE Entry(a, b, c: S.ADDRESS);
BEGIN
 Middle
END Entry;

PROCEDURE Run*;
BEGIN
 CheckEmpty(0, -1);
 Kernel.InstallTrapViewer(ViewTrap);
 Kernel.Try(Entry, 0, 0, 0);
 Kernel.InstallTrapViewer(NIL);
 ASSERT(reports = 1);
 CheckEmpty(0, -1);
 Log.String("Trap viewer: captured frames available during reporting and cleared after recovery"); Log.Ln
END Run;

PROCEDURE (VAR receiver: Left) Step, NEW;
 PROCEDURE Leaf;
 BEGIN
  INC(receiver.value);
  HALT(77)
 END Leaf;
BEGIN
 Leaf
END Step;

PROCEDURE (receiver: Right) Step, NEW;
 PROCEDURE Leaf;
 BEGIN
  INC(receiver.value);
  HALT(77)
 END Leaf;
BEGIN
 Leaf
END Step;

PROCEDURE EnterLeft(a, b, c: S.ADDRESS);
 VAR receiver: Left;
BEGIN
 receiver.value := 0;
 receiver.Step
END EnterLeft;

PROCEDURE EnterRight(a, b, c: S.ADDRESS);
 VAR receiver: Right;
BEGIN
 NEW(receiver);
 receiver.Step
END EnterRight;

PROCEDURE ViewQualified;
 VAR pos: INTEGER;
BEGIN
 pos := -1;
 IF reports = 0 THEN
  CheckFrame(0, "Left.Step.Leaf", pos);
  CheckFrame(1, "Left.Step", pos);
  CheckFrame(2, "EnterLeft", pos)
 ELSE
  CheckFrame(0, "Right.Step.Leaf", pos);
  CheckFrame(1, "Right.Step", pos);
  CheckFrame(2, "EnterRight", pos)
 END;
 INC(reports)
END ViewQualified;

PROCEDURE RunQualified*;
BEGIN
 reports := 0;
 Kernel.InstallTrapViewer(ViewQualified);
 Kernel.Try(EnterLeft, 0, 0, 0);
 Kernel.Try(EnterRight, 0, 0, 0);
 Kernel.InstallTrapViewer(NIL);
 ASSERT(reports = 2);
 CheckEmpty(0, -1);
 Log.String("Trap viewer: receiver and lexical procedure names distinguish both stacks"); Log.Ln
END RunQualified;

END NativeTrapViewerFrames.
