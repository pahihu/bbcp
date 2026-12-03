MODULE NativeHeap;
IMPORT S := SYSTEM, Kernel;
TYPE Node = POINTER TO RECORD value: INTEGER; next: Node END;
TYPE Final = POINTER TO RECORD value: INTEGER END;
VAR root: Node; values: POINTER TO ARRAY OF INTEGER; raw: POINTER TO ARRAY [untagged] OF CHAR; final: Final; finalized: INTEGER;
PROCEDURE (p: Final) FINALIZE-;
BEGIN INC(finalized,p.value) END FINALIZE;
PROCEDURE CreateFinal;
BEGIN NEW(final); final.value:=1; final:=NIL END CreateFinal;
PROCEDURE Finalized*(): INTEGER;
BEGIN RETURN finalized END Finalized;
PROCEDURE RawLength(IN text: ARRAY OF CHAR): INTEGER;
BEGIN RETURN LEN(text$) END RawLength;
PROCEDURE Main*(): INTEGER;
BEGIN
 raw:="Initialized"; ASSERT(LEN(raw^$)=11); ASSERT(RawLength(raw^$)=11);
 NEW(root); NEW(root.next);
 ASSERT(S.VAL(S.ADDRESS,Kernel.TypeOf(root^))=S.VAL(S.ADDRESS,S.TYP(Node))); root.value:=17; root.next.value:=20;
 NEW(values,4); values[0]:=root.value; values[3]:=root.next.value;
 Kernel.Collect;
 ASSERT(root.next.value=20); ASSERT(LEN(values)=4);
 CreateFinal;
 RETURN values[0]+values[3]
END Main;
END NativeHeap.
