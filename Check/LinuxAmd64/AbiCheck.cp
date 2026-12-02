MODULE AbiCheck;

	IMPORT SYSTEM, Kernel, LinDl, StdLog, AbiMath, AbiLibc;

	TYPE Sin = PROCEDURE [ccall] (x: SHORTREAL): SHORTREAL;

	PROCEDURE Run*;
		CONST expected = "1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19";
		VAR h: LinDl.HANDLE; f: Sin; x: SHORTREAL; n, res, i: INTEGER;
			buffer: ARRAY 100 OF SHORTCHAR;
			importing, imported, object: ARRAY 256 OF CHAR;
	BEGIN
		x := AbiMath.sinf(0.5);
		ASSERT(ABS(x - 0.47942554) < 0.00001, 100);
		ASSERT(ABS(AbiMath.sin(0.5) - 0.47942554) < 0.00001, 101);

		h := LinDl.dlopen("libm.so.6", LinDl.RTLD_LAZY);
		ASSERT(h # LinDl.NULL, 102);
		f := SYSTEM.VAL(Sin, LinDl.dlsym(h, "sinf"));
		ASSERT(f # NIL, 103);
		x := f(0.5);
		ASSERT(ABS(x - 0.47942554) < 0.00001, 104);
		ASSERT(LinDl.dlclose(h) = 0, 105);

		(* Overflow both register banks and put register arguments beyond disp8. *)
		n := AbiLibc.snprintf(SYSTEM.ADR(buffer), LEN(buffer),
			"%.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f %d %d %d %d %d",
			1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0,
			15, 16, 17, 18, 19);
		ASSERT(n = LEN(expected), 106);
		ASSERT(buffer = expected, 107);

		FOR i := 1 TO 2 DO
			Kernel.LoadMod("AbiMissing");
			Kernel.GetLoaderResult(res, importing, imported, object);
			ASSERT(res = Kernel.objNotFound, 108);
			ASSERT(importing = "AbiMissing", 109);
			ASSERT(imported = "libm.so.6.bbcp_missing_symbol", 110)
		END;
		StdLog.String("Linux amd64 ABI checks passed"); StdLog.Ln
	END Run;

END AbiCheck.
