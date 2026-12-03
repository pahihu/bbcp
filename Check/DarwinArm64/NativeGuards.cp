MODULE NativeGuards;
IMPORT NativeTypes;
TYPE B = POINTER TO NativeTypes.Base;
VAR base: NativeTypes.Base; derived: NativeTypes.Derived; p: B;
PROCEDURE Forward(VAR b: NativeTypes.Base): BOOLEAN;
BEGIN RETURN b IS NativeTypes.Derived END Forward;
PROCEDURE Guard(VAR b: NativeTypes.Base): INTEGER;
BEGIN ASSERT(Forward(b(NativeTypes.Derived))); RETURN b(NativeTypes.Derived).y END Guard;
PROCEDURE Good*(): INTEGER;
BEGIN
 derived.y:=37; ASSERT(~Forward(base)); ASSERT(Forward(derived)); RETURN Guard(derived)
END Good;
PROCEDURE Bad*();
BEGIN ASSERT(Guard(base)=0) END Bad;
PROCEDURE PointerGood*(): INTEGER;
BEGIN
 p:=NativeTypes.p; ASSERT(p IS NativeTypes.P); p(NativeTypes.P).y:=37;
 RETURN p(NativeTypes.P).y
END PointerGood;
PROCEDURE PointerIs*(): BOOLEAN;
BEGIN RETURN p IS NativeTypes.P END PointerIs;
PROCEDURE PointerBad*();
BEGIN ASSERT(p(NativeTypes.P).y=0) END PointerBad;
END NativeGuards.
