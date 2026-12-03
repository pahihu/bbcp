MODULE NativeIndirect;
IMPORT NativeCallbacks, NativeTypes;
TYPE B = POINTER TO NativeTypes.Base;
 Other = RECORD (NativeTypes.Base) z: INTEGER END;
 O = POINTER TO Other;
VAR p*: B; base: NativeTypes.Base; derived: NativeTypes.Derived;
 f: NativeCallbacks.Fn;
PROCEDURE Double(n: INTEGER): INTEGER;
BEGIN RETURN n+n END Double;
PROCEDURE Clear(): INTEGER;
BEGIN f:=NIL; RETURN 35 END Clear;
PROCEDURE Main*(): INTEGER;
VAR a: ARRAY 2 OF NativeCallbacks.Fn;
BEGIN
 ASSERT(f=NIL); f:=NativeCallbacks.Add;
 ASSERT(NativeCallbacks.Invoke(Double,18)=36);
 a[0]:=f; a[1]:=NativeCallbacks.Select();
 ASSERT(a[0](35)=37); ASSERT(a[1](35)=37);
 NativeCallbacks.Set(f);
 ASSERT(f(Clear())=37); ASSERT(f=NIL); RETURN 37
END Main;
PROCEDURE BadCall*(): INTEGER;
BEGIN RETURN f(1) END BadCall;
PROCEDURE WithRecord(VAR r: NativeTypes.Base): INTEGER;
BEGIN WITH r: NativeTypes.Derived DO RETURN r.y ELSE RETURN 0 END END WithRecord;
PROCEDURE WithMain*(): INTEGER;
BEGIN
 derived.y:=37; ASSERT(WithRecord(base)=0); RETURN WithRecord(derived)
END WithMain;
PROCEDURE WithPointer*(): INTEGER;
BEGIN
 WITH p: NativeTypes.P DO RETURN p.y ELSE RETURN 0 END
END WithPointer;
PROCEDURE Choice*(): INTEGER;
BEGIN
 WITH p: O DO RETURN p.z | p: NativeTypes.P DO RETURN p.y ELSE RETURN 0 END
END Choice;
PROCEDURE EmptyElse*();
BEGIN WITH p: NativeTypes.P DO p.y:=1 ELSE END END EmptyElse;
PROCEDURE BadWith*();
BEGIN WITH p: NativeTypes.P DO p.y:=1 END END BadWith;
END NativeIndirect.
