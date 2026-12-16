MODULE NativeLanguageTraps;
IMPORT SYSTEM, Kernel, DarwinPlatformHooks, Log := DevCompilerLog,
 NativePrimitives, NativeArrays, NativeIndirect, NativeGuards, NativeCase, NativeStringJoin;
VAR reports, actual: INTEGER;
PROCEDURE Viewer;
VAR pc,sp,fp,val: SYSTEM.ADDRESS; recursive: BOOLEAN;
BEGIN
 DarwinPlatformHooks.GetTrapInfo(pc,sp,fp,actual,val,recursive);
 INC(reports)
END Viewer;
PROCEDURE Fault(a,b,c: SYSTEM.ADDRESS);
VAR i: INTEGER; s: SHORTINT; flag: BOOLEAN;
BEGIN
 CASE SHORT(a) OF
 | 0: s:=NativePrimitives.Narrow()
 | 1: flag:=NativePrimitives.BadIncl()
 | 2: i:=NativePrimitives.BadShift()
 | 3: i:=NativePrimitives.BadAbs()
 | 4: i:=NativePrimitives.Overflow()
 | 5: i:=NativeArrays.InnerBounds()
 | 6: i:=NativeArrays.OuterBounds()
 | 7: NativeArrays.BadSize
 | 8: i:=NativeIndirect.BadCall()
 | 9: NativeIndirect.BadWith
 | 10: NativeGuards.Bad
 | 11: NativeCase.Bad
 | 12: NativeStringJoin.BadJoin
 | 13: NativeStringJoin.BadView
 END
END Fault;
PROCEDURE Expect(which,expected: INTEGER);
BEGIN
 reports:=0; actual:=-1;
 Kernel.InstallTrapViewer(Viewer);
 Kernel.Try(Fault,which,0,0);
 Kernel.InstallTrapViewer(NIL);
 Log.String("Trap case "); Log.Int(which); Log.String(": "); Log.Int(actual); Log.Ln;
 ASSERT(reports=1); ASSERT(actual=expected)
END Expect;
PROCEDURE Run*;
BEGIN
 ASSERT(NativeArrays.Main()=37);
 NEW(NativeIndirect.p);
 Expect(0,134); Expect(1,134); Expect(2,134); Expect(3,138); Expect(4,138);
 Expect(5,135); Expect(6,135); Expect(7,138);
 Expect(8,203); Expect(9,129); Expect(10,132); Expect(11,130); Expect(12,202); Expect(13,202);
 Log.String("Exact trap numbers and recovery OK"); Log.Ln
END Run;
END NativeLanguageTraps.
