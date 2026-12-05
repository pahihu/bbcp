MODULE DarwinHostCall;
(* Minimal reflective command service needed by original TextViews.Init.
   It handles exported parameterless commands, not StdInterpreter syntax. *)
IMPORT Dialog, Meta, Log:=DevCompilerLog;
TYPE Hook = POINTER TO RECORD (Dialog.CallHook) END;

PROCEDURE (h: Hook) Call*(IN proc,errorMsg: ARRAY OF CHAR; VAR res: INTEGER);
 VAR item: Meta.Item; ok: BOOLEAN;
BEGIN
 res:=1; Meta.LookupPath(proc,item);
 IF item.Valid() & (item.obj=Meta.procObj) THEN
  item.Call(ok); IF ok THEN res:=0 END
 END;
 IF res#0 THEN Log.String(proc); Log.String(": command failed"); Log.Ln END
END Call;

PROCEDURE Install;
 VAR hook: Hook;
BEGIN NEW(hook); Dialog.SetCallHook(hook)
END Install;
BEGIN Install
END DarwinHostCall.
