MODULE NativeDyn;
IMPORT Kernel, NativeDep, Host := DarwinKernelLib;
TYPE Node = POINTER TO RECORD value: INTEGER END;
VAR p: Node; result*: INTEGER;
PROCEDURE (n: Node) FINALIZE-;
BEGIN INC(NativeDep.finalized) END FINALIZE;
PROCEDURE Run*;
BEGIN
 ASSERT(Host.PageSize()>0);
 NEW(p); p.value:=NativeDep.Add(17); Kernel.Collect; ASSERT(p.value=37); result:=p.value
END Run;
PROCEDURE Drop*;
BEGIN p:=NIL END Drop;
BEGIN Run
CLOSE INC(NativeDep.closed); result:=0
END NativeDyn.
