MODULE NativeLanguageBatch;
IMPORT Log := DevCompilerLog, NativeCase, NativePrimitives, NativeArrays,
 NativeTypes, NativeGuards, NativeIndirect, NativeHeap, NativeMethods;
TYPE Derived = RECORD (NativeMethods.Base) extra: INTEGER END;
 P = POINTER TO Derived;
PROCEDURE (p: P) Value(n: INTEGER): INTEGER;
BEGIN RETURN p.x+p.extra+n END Value;
PROCEDURE (VAR r: Derived) Code(): INTEGER;
BEGIN RETURN r.extra END Code;
PROCEDURE Scalars*;
BEGIN
 ASSERT(NativeCase.Main()=37);
 ASSERT(NativePrimitives.Main()=37);
 ASSERT(NativePrimitives.NewSmall()=37);
 Log.String("CASE, scalar, SET, shifts, bit reinterpretation and overlapping MOVE OK"); Log.Ln
END Scalars;
PROCEDURE Arrays*;
BEGIN
 ASSERT(NativeArrays.Main()=37);
 ASSERT(NativeArrays.Root()=7);
 Log.String("Multidimensional arrays, open array modes, stacked arguments and expression roots OK"); Log.Ln
END Arrays;
PROCEDURE Records*;
VAR p: P; r: Derived;
BEGIN
 ASSERT(NativeTypes.Main()=37);
 ASSERT(NativeGuards.Good()=37);
 ASSERT(NativeGuards.PointerGood()=37);
 ASSERT(NativeTypes.Root()=37);
 NEW(p); p.x:=10; p.extra:=20;
 ASSERT(NativeMethods.Virtual(p,7)=37);
 r.x:=10; r.extra:=25;
 ASSERT(NativeMethods.Dynamic(r)=37);
 Log.String("Record extension, pointer guards, virtual methods and dynamic VAR tags OK"); Log.Ln
END Records;
PROCEDURE Indirect*;
VAR p: NativeTypes.P;
BEGIN
 ASSERT(NativeIndirect.Main()=37);
 ASSERT(NativeIndirect.WithMain()=37);
 NEW(p); p.y:=37; NativeIndirect.p:=p;
 ASSERT(NativeIndirect.WithPointer()=37);
 ASSERT(NativeIndirect.Choice()=37);
 NEW(NativeIndirect.p);
 ASSERT(NativeIndirect.WithPointer()=0);
 ASSERT(NativeIndirect.Choice()=0);
 NativeIndirect.EmptyElse;
 Log.String("Indirect calls, procedure variables, WITH alternatives and ELSE OK"); Log.Ln
END Indirect;
PROCEDURE Heap*;
BEGIN
 ASSERT(NativeHeap.Main()=37);
 Log.String("Heap allocation, explicit collection and descriptor identity OK"); Log.Ln
END Heap;
PROCEDURE Run*;
BEGIN Scalars; Arrays; Records; Indirect; Heap END Run;
END NativeLanguageBatch.
