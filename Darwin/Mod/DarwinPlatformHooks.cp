MODULE DarwinPlatformHooks;
(** Adapter for the prepared ARM64 Kernel.Platform. A concrete Darwin
    platform installs Bind during Setup and returns Try as its try hook.
    Its GetTrapInfo method delegates to GetTrapInfo below. The adapter
    does not replace the platform's memory, console or loader methods. *)
IMPORT S := SYSTEM, Kernel, Host := DarwinKernelLib;

PROCEDURE Call(target, signature: S.ADDRESS; signatureBytes: INTEGER;
    values: S.ADDRESS; count: INTEGER; OUT result: LONGINT): BOOLEAN;
BEGIN RETURN Host.SignatureCallCP(target,signature,signatureBytes,values,count,result) # 0
END Call;

PROCEDURE Scan(visit: PROCEDURE (candidate: LONGINT)): BOOLEAN;
BEGIN RETURN Host.ScanRootsAddress(S.VAL(S.ADDRESS,visit)) # 0
END Scan;

PROCEDURE Fpu(): BOOLEAN;
BEGIN RETURN Host.InitFpu() # 0
END Fpu;

PROCEDURE TrapFrame(index: INTEGER; OUT pc, fp: S.ADDRESS): INTEGER;
BEGIN
 pc:=0; fp:=0;
 RETURN Host.TrapFrame(index,pc,fp)
END TrapFrame;

PROCEDURE TrapValue(index, offset, width: INTEGER; OUT value: LONGINT): INTEGER;
BEGIN
 value := 0;
 RETURN Host.TrapValue(index, offset, width, value)
END TrapValue;

PROCEDURE TrapIndirect(index, offset, width: INTEGER; OUT value: LONGINT): INTEGER;
BEGIN
 value := 0;
 RETURN Host.TrapIndirect(index, offset, width, value)
END TrapIndirect;

PROCEDURE TrapIndirectAt(index, offset, displacement, width: INTEGER; OUT value: LONGINT): INTEGER;
BEGIN
 value := 0;
 RETURN Host.TrapIndirectAt(index, offset, displacement, width, value)
END TrapIndirectAt;

PROCEDURE Bind*(VAR p: Kernel.Platform);
BEGIN
 p.NativeCall:=Call; p.NativeScan:=Scan; p.NativeFpu:=Fpu;
 Kernel.InstallTrapFrames(TrapFrame);
 Kernel.InstallTrapValues(TrapValue);
 Kernel.InstallTrapIndirect(TrapIndirect);
 Kernel.InstallTrapIndirectAt(TrapIndirectAt)
END Bind;

PROCEDURE Try*(h: Kernel.TryHandler; a,b,c: S.ADDRESS);
VAR m: Kernel.Module; offs,status: INTEGER; body,handler: S.ADDRESS;
BEGIN
 ASSERT(h#NIL); body:=S.VAL(S.ADDRESS,h); handler:=S.ADR(Kernel.HandleTrap);
 Kernel.SearchProcVar(body,m,offs);
 IF (m#NIL) & (m.csize>0) THEN
  status:=Host.TryNativeAddress(body,a,b,c,handler,m.code,m.code+LONG(m.csize))
 ELSE
  status:=Host.TryAddress(body,a,b,c,handler)
 END;
 (* -1 denotes setup failure; never execute an unprotected fallback. *)
 ASSERT(status>=0,20)
END Try;

(* The concrete Platform.LoadDll and ThisDllObj methods delegate here.
   The OCF foreign fingerprint describes the declaration, not a runtime
   C signature supplied by dyld; the compiler validates the ABI subset. *)
PROCEDURE LoadDll*(IN name: ARRAY OF CHAR; VAR ok: BOOLEAN);
BEGIN
 ok := FALSE;
 IF LEN(name)>0 THEN ok:=Host.LoadLibrary(S.ADR(name[0]),LEN(name))#0 END
END LoadDll;

PROCEDURE ThisDllObj*(mode,fprint: INTEGER; IN dll,name: ARRAY OF CHAR): S.ADDRESS;
BEGIN
 IF (mode#4) OR (LEN(dll)=0) OR (LEN(name)=0) THEN RETURN 0 END;
 RETURN Host.LibrarySymbol(S.ADR(dll[0]),LEN(dll),S.ADR(name[0]),LEN(name))
END ThisDllObj;

PROCEDURE GetTrapInfo*(VAR pc,sp,fp: S.ADDRESS; VAR err: INTEGER; VAR val: S.ADDRESS; OUT recursive: BOOLEAN);
VAR r: INTEGER;
BEGIN
 pc:=0; sp:=0; fp:=0; err:=0; val:=0; recursive:=FALSE;
 IF Host.TrapInfo(pc,sp,fp,err,val,r)#0 THEN recursive:=r#0 END
END GetTrapInfo;
END DarwinPlatformHooks.
