MODULE NativeTrapViewerFrames;
IMPORT S := SYSTEM, Kernel, Log := DevCompilerLog;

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

END NativeTrapViewerFrames.
