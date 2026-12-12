MODULE NativeTrapStack;
IMPORT S := SYSTEM, Kernel, Hooks := DarwinPlatformHooks, Log := DevCompilerLog;

VAR reports, number: INTEGER;

PROCEDURE ViewTrap;
 VAR pc, sp, fp, value: S.ADDRESS; recursive: BOOLEAN;
BEGIN
 Hooks.GetTrapInfo(pc, sp, fp, number, value, recursive);
 IF (pc # 0) & ~recursive THEN INC(reports) END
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
 Kernel.InstallTrapViewer(ViewTrap);
 Kernel.Try(Entry, 0, 0, 0);
 Kernel.InstallTrapViewer(NIL);
 ASSERT((reports = 1) & (number = 77));
 Log.String("Trap stack: recovered from HALT(77)"); Log.Ln
END Run;

END NativeTrapStack.
