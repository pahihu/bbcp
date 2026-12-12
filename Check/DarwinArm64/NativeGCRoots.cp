MODULE NativeGCRoots;
IMPORT Kernel, Log := DevCompilerLog;

TYPE
 Node = POINTER TO RECORD value: INTEGER; next: Node END;
 Pair = RECORD links: ARRAY 2 OF Node END;
 Graph = POINTER TO ARRAY OF Pair;
 Final = POINTER TO RECORD child: Node END;

VAR finalized: INTEGER; rescued: Final;

PROCEDURE (p: Final) FINALIZE-;
BEGIN
 ASSERT(p.child.value = 37);
 INC(finalized);
 rescued := p
END FINALIZE;

PROCEDURE NewNode(value: INTEGER): Node;
 VAR p: Node;
BEGIN
 NEW(p); p.value := value; RETURN p
END NewNode;

PROCEDURE GraphRoots;
 VAR local: Pair; graph: Graph;
 PROCEDURE CollectFromNested;
 BEGIN
  Kernel.Collect;
  ASSERT(graph[1].links[1].value = 37)
 END CollectFromNested;
BEGIN
 local.links[1] := NewNode(17);
 NEW(graph, 2);
 graph[1].links[1] := NewNode(37);
 graph[1].links[1].next := local.links[1];
 CollectFromNested;
 ASSERT(graph[1].links[1].next = local.links[1]);
 graph := NIL;
 Kernel.Collect;
 ASSERT(local.links[1].value = 17)
END GraphRoots;

PROCEDURE QueueFinalizer;
 VAR p: Final;
BEGIN
 NEW(p); p.child := NewNode(37); p := NIL
END QueueFinalizer;

PROCEDURE CheckResurrection;
BEGIN
 ASSERT((finalized = 1) & (rescued # NIL));
 Kernel.Collect;
 ASSERT((finalized = 1) & (rescued.child.value = 37));
 rescued := NIL
END CheckResurrection;

PROCEDURE Run*;
 VAR i: INTEGER;
BEGIN
 GraphRoots;
 QueueFinalizer;
 Kernel.FastCollect;
 ASSERT(Kernel.WouldFinalize() & (finalized = 0));
 FOR i := 1 TO 4 DO Kernel.Collect END;
 CheckResurrection;
 FOR i := 1 TO 4 DO Kernel.Collect END;
 ASSERT((finalized = 1) & (rescued = NIL));
 Log.String("GC: nested stack roots, heap array pointer maps, finalization and resurrection OK"); Log.Ln
END Run;

END NativeGCRoots.
