MODULE KernelBridgeCheck;
	IMPORT SYSTEM, Host := DarwinKernelLib, Kernel := DarwinKernel;
	VAR reported, seen: INTEGER; wanted: LONGINT;

	PROCEDURE [ccall] Visit (candidate: LONGINT);
	BEGIN IF candidate = wanted THEN INC(seen) END
	END Visit;

	PROCEDURE [ccall] Trap;
		VAR pc, sp, fp, v: LONGINT; e, recursive: INTEGER;
	BEGIN
		IF Host.TrapInfo(pc, sp, fp, e, v, recursive) # 0 THEN
			IF (pc # 0) & (sp # 0) & (fp # 0) & (recursive = 0) THEN reported := e END
		END
	END Trap;

	PROCEDURE [ccall] Fail (a,b,c: LONGINT);
	BEGIN HALT(42)
	END Fail;

	PROCEDURE [ccall] Good (a,b,c: LONGINT);
	BEGIN reported := SHORT(a+b+c)
	END Good;

	PROCEDURE Mixed (x: REAL; y: INTEGER; z: SHORTREAL): REAL;
	BEGIN RETURN x+y+z
	END Mixed;

	PROCEDURE Main* (): INTEGER;
		VAR sig: ARRAY 48 OF BYTE; a, v, result: LONGINT; args: ARRAY 3 OF LONGINT;
			x: REAL; y: SHORTREAL; n: INTEGER;
	BEGIN
		a := SYSTEM.ADR(sig[0]);
		(* signature wire layout: result, count, then packed id/type pairs *)
		SYSTEM.PUT(a, 8L); SYSTEM.PUT(a+8, 3);
		SYSTEM.PUT(a+12, 10); SYSTEM.PUT(a+16, 8L);
		SYSTEM.PUT(a+24, 10); SYSTEM.PUT(a+28, 6L);
		SYSTEM.PUT(a+36, 10); SYSTEM.PUT(a+40, 7L);
		x := 3.25; y := 0.75; SYSTEM.GET(SYSTEM.ADR(x), args[0]);
		args[1] := -2; SYSTEM.GET(SYSTEM.ADR(y), n); args[2] := LONG(n);
		ASSERT(Kernel.CallSignature(SYSTEM.ADR(Mixed), a, LEN(sig), args, 3, result));
		SYSTEM.GET(SYSTEM.ADR(result), x); ASSERT(x = 2.0);
		ASSERT(~Kernel.CallSignature(SYSTEM.ADR(Mixed), a, LEN(sig)-1, args, 3, result));
		wanted := 123456789012345L; v := wanted;
		ASSERT(Host.ScanRoots(Visit) # 0); ASSERT(seen > 0);
		ASSERT(v = wanted);
		ASSERT(Host.Try(Fail, 0, 0, 0, Trap) = 0); ASSERT(reported = 42);
		ASSERT(Host.Try(Good, 1, 2, 3, Trap) # 0); ASSERT(reported = 6);
		RETURN 37
	END Main;
END KernelBridgeCheck.
