MODULE DarwinPlatform;
IMPORT S := SYSTEM, Kernel, Host := DarwinKernelLib, Hooks := DarwinPlatformHooks;

CONST
    darwin* = 53; (* distinct from Dialog's existing BSD IDs 50..52 *)
    clusterSize = 1024 * 1024;

TYPE
    Platform = RECORD (Kernel.Platform) END;
VAR
    page: INTEGER;
    stackLow, stackHigh: S.ADDRESS;
    instance: RECORD tag: S.ADDRESS; p: Platform END;

PROCEDURE String(IN msg: ARRAY OF CHAR);
BEGIN IF LEN(msg)>0 THEN Host.String(S.ADR(msg[0]),LEN(msg)) END
END String;

PROCEDURE Ln;
BEGIN Host.Ln
END Ln;

PROCEDURE (VAR p: Platform) PageSize(): INTEGER;
BEGIN RETURN page
END PageSize;

PROCEDURE (VAR p: Platform) ProtectMemRead(addr: S.ADDRESS; size: INTEGER): BOOLEAN;
BEGIN RETURN Host.Protect(addr,size,0)#0
END ProtectMemRead;

PROCEDURE (VAR p: Platform) ProtectMemExec(addr: S.ADDRESS; size: INTEGER): BOOLEAN;
BEGIN RETURN Host.Protect(addr,size,1)#0
END ProtectMemExec;

PROCEDURE (VAR p: Platform) AllocateModMem(size: INTEGER; OUT addr: S.ADDRESS; forCode: BOOLEAN);
BEGIN addr:=Host.Map(size)
END AllocateModMem;

PROCEDURE (VAR p: Platform) DeallocateModMem(addr: S.ADDRESS; size: INTEGER; release: BOOLEAN);
VAR flag: INTEGER;
BEGIN IF release THEN flag:=1 ELSE flag:=0 END; ASSERT(Host.Unmap(addr,size,flag)#0,20)
END DeallocateModMem;

PROCEDURE (VAR p: Platform) Commit(base,committed,capacity,request: S.ADDRESS; OUT granted: S.ADDRESS);
BEGIN HALT(20) (* multi-cluster, no gradual commit *)
END Commit;

PROCEDURE (VAR p: Platform) AllocateClusterMem(VAR size: S.ADDRESS; OUT base,capacity: S.ADDRESS);
VAR required, preferred: S.ADDRESS;
BEGIN
    base:=0; capacity:=0;
    IF (size<=0) OR (size>=80000000L-page) THEN RETURN END;
    required:=(size+page-1) DIV page *page;
    preferred:=MAX(required,LONG(clusterSize));
    base:=Host.Map(preferred);
    IF (base=0) & (preferred#required) THEN preferred:=required; base:=Host.Map(preferred) END;
    IF base#0 THEN size:=preferred; capacity:=preferred END
END AllocateClusterMem;

PROCEDURE (VAR p: Platform) DeallocateClusterMem(base: S.ADDRESS; size: INTEGER);
BEGIN ASSERT(Host.Unmap(base,size,1)#0,20)
END DeallocateClusterMem;

PROCEDURE (VAR p: Platform) InActivationStack(pc: S.ADDRESS): BOOLEAN;
BEGIN RETURN (pc>=stackLow) & (pc<stackHigh)
END InActivationStack;

PROCEDURE (VAR p: Platform) IsReadable(from,to: S.ADDRESS): BOOLEAN;
BEGIN RETURN Host.Readable(from,to)#0
END IsReadable;

PROCEDURE (VAR p: Platform) GetTrapInfo(VAR pc,sp,fp: S.ADDRESS; VAR err: INTEGER; VAR val: S.ADDRESS; OUT recursive: BOOLEAN);
BEGIN Hooks.GetTrapInfo(pc,sp,fp,err,val,recursive)
END GetTrapInfo;

PROCEDURE (VAR p: Platform) InitModule(mod: Kernel.Module);
BEGIN
    (* Linked bootstrap code is protected by the image loader before entry.
       StdLoader protects dynamic code before invoking the module body. *)
    ASSERT(mod#NIL)
END InitModule;

PROCEDURE (VAR p: Platform) GetLoadTime(OUT loadTime: ARRAY OF SHORTINT);
BEGIN ASSERT(LEN(loadTime)>=6); ASSERT(Host.LoadTime(S.ADR(loadTime[0]))#0,20)
END GetLoadTime;

PROCEDURE (VAR p: Platform) LoadDll(IN name: ARRAY OF CHAR; VAR ok: BOOLEAN);
BEGIN Hooks.LoadDll(name,ok)
END LoadDll;

PROCEDURE (VAR p: Platform) ThisDllObj(mode,fprint: INTEGER; IN dll,name: ARRAY OF CHAR): S.ADDRESS;
BEGIN RETURN Hooks.ThisDllObj(mode,fprint,dll,name)
END ThisDllObj;

PROCEDURE (VAR p: Platform) Start(cmd: Kernel.Command);
BEGIN ASSERT(cmd#NIL); cmd()
END Start;

PROCEDURE (VAR p: Platform) Terminate(exitCode: INTEGER);
BEGIN Host.Exit(exitCode); HALT(20)
END Terminate;

PROCEDURE (VAR p: Platform) FatalError(id: INTEGER; IN str: ARRAY OF CHAR);
BEGIN String(str); Ln; Host.Exit(1); HALT(20)
END FatalError;

PROCEDURE (VAR p: Platform) Time(): LONGINT;
VAR time: LONGINT;
BEGIN time:=Host.Time(); ASSERT(time>=0,20); RETURN time
END Time;

PROCEDURE (VAR p: Platform) Setup(baseStack: S.ADDRESS; opts: SET; OUT id: INTEGER;
    OUT eoln: Kernel.Eoln; VAR monoClusterMem: BOOLEAN; OUT gradualCommit: BOOLEAN;
    VAR physicalMemory: INTEGER; OUT try: PROCEDURE(h: Kernel.TryHandler; a,b,c: S.ADDRESS));
BEGIN
    id:=darwin; eoln:=0AX; monoClusterMem:=FALSE; gradualCommit:=FALSE;
    p.String:=String; p.Ln:=Ln; try:=Hooks.Try;
    Hooks.Bind(p);
    ASSERT(Host.StackBounds(stackLow,stackHigh)#0,20);
    ASSERT((baseStack>=stackLow) & (baseStack<stackHigh),20)
END Setup;

PROCEDURE Init;
BEGIN
    page:=Host.PageSize(); ASSERT(page>0,20);
    (* Same static tag + record idiom as LinKernel, before NEW is usable. *)
    instance.tag:=S.VAL(S.ADDRESS,S.TYP(Platform));
    Kernel.SetPlatform(S.VAL(S.PTR,S.ADR(instance.p)));
    Kernel.SetErr(String,Ln)
END Init;

BEGIN Init
END DarwinPlatform.
