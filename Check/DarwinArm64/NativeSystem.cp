MODULE NativeSystem;
IMPORT SYSTEM, NativeCallbacks, NativeTypes;
VAR target: INTEGER; r: NativeTypes.Derived;
PROCEDURE Main*(): INTEGER;
VAR a: SYSTEM.ADDRESS; v: INTEGER; f: NativeCallbacks.Fn;
BEGIN
 a:=SYSTEM.ADR(target);
 SYSTEM.PUT(a, 35);
 SYSTEM.GET(a,v);
 ASSERT(v=35); ASSERT(target=35);
 a:=SYSTEM.ADR(r.y); SYSTEM.PUT(a,v);
 SYSTEM.GET(a,v); ASSERT(r.y=35);
 a:=SYSTEM.ADR(f); f:=NativeCallbacks.Add;
 SYSTEM.GET(a,f);
 ASSERT(SYSTEM.ADR(NativeCallbacks.Add)#0);
 ASSERT(SYSTEM.ADR(NativeTypes.Derived)#0);
 RETURN f(v)
END Main;
END NativeSystem.
