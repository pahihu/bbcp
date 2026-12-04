MODULE NativeTestCall;
(* Headless reflective command hook; no font or GUI substitutes. *)
IMPORT Dialog, Meta;
TYPE CallHook = POINTER TO RECORD (Dialog.CallHook) END;
PROCEDURE (h: CallHook) Call*(IN proc,errorMsg: ARRAY OF CHAR; VAR res: INTEGER);
 VAR i: Meta.Item; ok: BOOLEAN;
BEGIN
 Meta.LookupPath(proc,i); ASSERT(i.Valid()); i.Call(ok); ASSERT(ok); res:=0
END Call;
PROCEDURE Init;
 VAR h: CallHook;
BEGIN NEW(h); Dialog.SetCallHook(h)
END Init;
BEGIN Init
END NativeTestCall.
