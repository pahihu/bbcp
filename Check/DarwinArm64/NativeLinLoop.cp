MODULE NativeLinLoop;
IMPORT SYSTEM, Kernel, Services, Loop, GLib:=LinGtk2GLib, Log:=DevCompilerLog;
TYPE TestAction = POINTER TO RECORD (Services.Action) END;
VAR events, validations, actions: INTEGER;
    source: GLib.guint;
PROCEDURE (a: TestAction) Do;
BEGIN INC(actions)
END Do;
PROCEDURE [ccall] Tick(data: GLib.gpointer): GLib.gboolean;
BEGIN
 ASSERT(data=100000001L);
 INC(events);
 RETURN 1
END Tick;
PROCEDURE Iterate;
 VAR res: GLib.gboolean;
BEGIN res:=GLib.g_main_context_iteration(NIL,1); ASSERT(res#0)
END Iterate;
PROCEDURE Validate;
BEGIN INC(validations)
END Validate;
PROCEDURE Done(): BOOLEAN;
BEGIN RETURN events>=3
END Done;
PROCEDURE Run*;
 VAR a,b: TestAction; res: GLib.gboolean;
BEGIN
 events:=0; validations:=0; actions:=0;
 NEW(a); NEW(b);
 Services.DoLater(a,Services.immediately);
 Services.DoLater(b,Services.now);
 source:=GLib.g_timeout_add(1,SYSTEM.ADR(Tick),100000001L); ASSERT(source#0);
 Loop.quantum:=1;
 Loop.Start(Iterate,Validate,Done);
 res:=GLib.g_source_remove(source); ASSERT(res#0);
 ASSERT(events>=3); ASSERT(validations>=3); ASSERT(actions=2);
 Kernel.Collect;
 Log.String("Original Loop: GLib timer, immediate and scheduled actions, validation and exit OK"); Log.Ln
END Run;
END NativeLinLoop.
