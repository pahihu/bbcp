MODULE NativeServices;
IMPORT SYSTEM, Kernel, Services, DevCompilerLog;
TYPE Base = EXTENSIBLE RECORD x: INTEGER END;
     Derived = RECORD (Base) y: INTEGER END;
     Action = POINTER TO RECORD (Services.Action) END;
     Urgent = POINTER TO RECORD (Services.InsistentAction) END;
     Safe = RECORD (Services.SafeRecAction) fail: BOOLEAN END;
VAR calls, urgentCalls, reports: INTEGER;

PROCEDURE Viewer;
BEGIN INC(reports) END Viewer;

PROCEDURE (a: Action) Do;
BEGIN INC(calls) END Do;
PROCEDURE (a: Urgent) Do;
BEGIN INC(urgentCalls) END Do;
PROCEDURE (VAR a: Safe) DoRec(VAR rec: ANYREC);
BEGIN
 ASSERT(rec IS Derived);
 WITH rec: Derived DO
  IF a.fail THEN ASSERT(FALSE,99) ELSE INC(rec.x,rec.y) END
 END
END DoRec;

PROCEDURE Pair(VAR rec: ANYREC; expected: SYSTEM.ADDRESS);
BEGIN
 ASSERT(SYSTEM.ADR(rec)=expected);
 ASSERT(rec IS Derived);
 WITH rec: Derived DO INC(rec.x,1) END
END Pair;

PROCEDURE Run*;
 VAR d: Derived; b: Base; a: Action; u: Urgent; safe: Safe; name: ARRAY 128 OF CHAR;
BEGIN
 d.x:=3; d.y:=4;
 Pair(SYSTEM.THISRECORD(SYSTEM.ADR(d),SYSTEM.VAL(SYSTEM.ADDRESS,SYSTEM.TYP(d))),SYSTEM.ADR(d));
 ASSERT(d.x=4);
 ASSERT(~Services.SameType(d,b)); ASSERT(Services.IsExtensionOf(d,b));
 Services.GetTypeName(d,name); ASSERT(name="NativeServices.Derived");
 Services.TryRec(safe,d); ASSERT(~safe.trapped); ASSERT(d.x=8);
 Kernel.InstallTrapViewer(Viewer);
 safe.fail:=TRUE;
 Services.TryRec(safe,d); ASSERT(safe.trapped); ASSERT(d.x=8); ASSERT(reports=1);
 Kernel.InstallTrapViewer(NIL);
 safe.fail:=FALSE;
 Services.TryRec(safe,d); ASSERT(~safe.trapped); ASSERT(d.x=12);
 NEW(a); NEW(u);
 Services.DoLater(a,Services.now); Services.DoLater(a,Services.now);
 Services.DoLater(u,Services.now); Kernel.Collect;
 Services.actionHook.StepInsistent; ASSERT((calls=0)&(urgentCalls=1));
 Services.actionHook.Step; ASSERT((calls=1)&(urgentCalls=1));
 Services.DoLater(a,Services.immediately); Services.actionHook.Loop; ASSERT(calls=2);
 Services.DoLater(a,Services.now); Services.RemoveAction(a); Services.actionHook.Step; ASSERT(calls=2);
 DevCompilerLog.String("Original Services scheduling, tagged records and TryRec passed"); DevCompilerLog.Ln
END Run;
END NativeServices.
