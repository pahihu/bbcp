MODULE NativeLoopTrap;
IMPORT SYSTEM, Kernel, Services, Loop, Log:=DevCompilerLog;
TYPE Task = POINTER TO RECORD (Services.Action) END;
     Cleaner = POINTER TO RECORD (Kernel.TrapCleaner) END;
     SignalAction = RECORD (Services.SafeAction) n: INTEGER END;
VAR events, reports, completed, actions, cleanups, validations: INTEGER;
    expected: INTEGER; module, proc: Kernel.Name;
    pos: INTEGER;

PROCEDURE Viewer;
BEGIN
 INC(reports);
 ASSERT(Kernel.err=expected);
 ASSERT(Kernel.GetTrapFrame(0,module,proc,pos)=1);
 IF expected=20 THEN ASSERT(module="Kernel")
 ELSE ASSERT(module="NativeLoopTrap") END;
 Log.String("Loop trap "); Log.Int(Kernel.err);
 Log.String(" in "); Log.String(module); Log.String("."); Log.String(proc); Log.Ln
END Viewer;

PROCEDURE (c: Cleaner) Cleanup;
BEGIN INC(cleanups) END Cleanup;

PROCEDURE (a: Task) Do;
BEGIN INC(actions) END Do;

PROCEDURE Nested(a,b,c: SYSTEM.ADDRESS);
BEGIN HALT(78) END Nested;

PROCEDURE (VAR s: SignalAction) Do;
VAR small: SHORTINT;
BEGIN small:=SHORT(s.n); Log.Int(small) END Do;

PROCEDURE Fault(address: SYSTEM.ADDRESS);
VAR x: INTEGER;
BEGIN SYSTEM.GET(address,x); Log.Int(x) END Fault;

PROCEDURE Iterate;
VAR a: Task; c: Cleaner; signal: SignalAction;
BEGIN
 INC(events);
 CASE events OF
 | 1: NEW(c); Kernel.PushTrapCleaner(c); expected:=77; HALT(77)
 | 2: expected:=20; Kernel.Start(NIL)
 | 3: expected:=78; Kernel.Try(Nested,0,0,0);
      ASSERT(reports=3); INC(completed)
 | 4: expected:=134; signal.n:=100000000; Services.Try(signal);
      ASSERT(signal.trapped & (reports=4)); INC(completed)
 | 5: expected:=203; Fault(0)
 | 6: NEW(a); Services.DoLater(a,Services.immediately); INC(completed)
 ELSE INC(completed)
 END
END Iterate;

PROCEDURE Validate;
BEGIN INC(validations) END Validate;

PROCEDURE Done(): BOOLEAN;
BEGIN RETURN (events>=6)&(actions=1) END Done;

PROCEDURE Run*;
BEGIN
 Kernel.InstallTrapViewer(Viewer);
 Loop.Start(Iterate,Validate,Done);
 Kernel.InstallTrapViewer(NIL);
 ASSERT((reports=5)&(cleanups=1)&(events>=7)&(completed>=4)&(actions=1)&(validations>=3));
 ASSERT(Kernel.GetTrapFrame(0,module,proc,pos)=-1);
 Log.String("Loop recovered from dynamic and linked traps, nested Try, Services.Try and continued scheduled actions"); Log.Ln
END Run;
END NativeLoopTrap.
