MODULE NativeLinDialogProcess;
IMPORT SYSTEM, Dialog, Kernel, Services, LinDialogProcess,
    GLib:=LinGtk2GLib, Log:=DevCompilerLog;
TYPE Action = POINTER TO RECORD (Services.Action) END;
VAR completed: INTEGER;
PROCEDURE (a: Action) Do;
BEGIN INC(completed)
END Do;
PROCEDURE Run*;
VAR a,b: Action; res,i: INTEGER; cmd: ARRAY 128 OF CHAR;
BEGIN
    completed:=0; NEW(a); NEW(b);
    cmd:='sleep 0.1; printf x > "$BBCP_PROCESS_WITNESS"';
    (* Use a non-ASCII byte sequence and CR as a shell command separator. *)
    cmd[9]:=0DX; cmd[18]:=00E1X;
    LinDialogProcess.RunExternalAndCallback(cmd,a);
    LinDialogProcess.RunExternalAndCallback("exit 7",b);
    Dialog.RunExternal("exit 0");
    a:=NIL; b:=NIL; Kernel.Collect;
    ASSERT(completed=0);
    i:=0;
    WHILE LinDialogProcess.Pending()&(i<10000) DO
        res:=GLib.g_main_context_iteration(NIL,0);
        Services.actionHook.Step;
        GLib.g_usleep(1000);
        INC(i)
    END;
    ASSERT(~LinDialogProcess.Pending());
    Services.actionHook.Step;
    ASSERT(completed=2);
    Kernel.Collect;
    Services.actionHook.Step;
    ASSERT(completed=2);
    Log.String("Original LinDialog external processes: asynchronous shell, nonzero exit, deferred callbacks and GC OK"); Log.Ln
END Run;
PROCEDURE Open*;
VAR i,res: INTEGER; name: ARRAY 32 OF CHAR;
BEGIN
    name:="-a b; literal";
    Dialog.OpenExternal(name);
    ASSERT(LinDialogProcess.Pending());
    i:=0;
    WHILE LinDialogProcess.Pending()&(i<10000) DO
        res:=GLib.g_main_context_iteration(NIL,0); GLib.g_usleep(1000); INC(i)
    END;
    ASSERT(~LinDialogProcess.Pending());
    Log.String("Original LinDialog OpenExternal: literal filename and child reaping OK"); Log.Ln
END Open;
END NativeLinDialogProcess.
