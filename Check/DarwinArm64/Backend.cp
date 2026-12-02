MODULE Backend;
	IMPORT SYSTEM, HostMath, HostSort, Utf;
	TYPE
		Vector = ARRAY 3 OF INTEGER;
		Base = EXTENSIBLE RECORD ready: BOOLEAN; code: SHORTCHAR END;
		Item = POINTER TO RECORD (Base)
			value: REAL;
			cells: Vector;
			next: Item
		END;
		List = POINTER TO ARRAY OF INTEGER;
		Callback = PROCEDURE (a: INTEGER): INTEGER;

	PROCEDURE Sum (IN a: ARRAY OF INTEGER): INTEGER;
		VAR i, result: INTEGER;
	BEGIN
		WHILE i < LEN(a) DO INC(result, a[i]); INC(i) END;
		RETURN result
	END Sum;

	PROCEDURE IsReady (IN item: Base): BOOLEAN;
	BEGIN RETURN item.ready
	END IsReady;

	PROCEDURE Recursive (VAR result: INTEGER; start: INTEGER);
		PROCEDURE Accumulate (n: INTEGER);
			PROCEDURE Add;
			BEGIN INC(result, start + n) END Add;
		BEGIN
			Add;
			IF n > 0 THEN Accumulate(n - 1) END
		END Accumulate;
	BEGIN Accumulate(2)
	END Recursive;

	PROCEDURE PlusOne (a: INTEGER): INTEGER;
	BEGIN RETURN a + 1
	END PlusOne;

	PROCEDURE [ccall] Compare (a, b: SYSTEM.PTR): INTEGER;
		VAR x, y: INTEGER;
	BEGIN
		SYSTEM.GET(SYSTEM.VAL(SYSTEM.ADDRESS, a), x);
		SYSTEM.GET(SYSTEM.VAL(SYSTEM.ADDRESS, b), y);
		RETURN x - y
	END Compare;

	PROCEDURE Main* (): INTEGER;
		VAR a, b: Vector; first, second: Item; list: List; i, exponent, result: INTEGER;
			short: SHORTREAL; fraction: REAL; callback: Callback; bits: SET;
			input, output: ARRAY 8 OF SHORTCHAR; wide: ARRAY 8 OF CHAR;
	BEGIN
		i := 1;
		a[i] := 3;
		a[0] := 2;
		b := a;
		ASSERT(Sum(b) = 5);
		NEW(first); NEW(second);
		ASSERT(first.next = NIL);
		first.next := second;
		first.next.value := 2.5;
		first.cells[2] := 4;
		first.ready := TRUE;
		ASSERT(IsReady(first^));
		ASSERT(second.value = 2.5);
		ASSERT(Sum(first.cells) = 4);
		ASSERT(SYSTEM.ADR(first.value) - SYSTEM.ADR(first^) = 8);
		NEW(list, 4);
		list[3] := 8;
		ASSERT(Sum(list^) = 8);
		Recursive(result, 10);
		ASSERT(result = 33);
		bits := {i..4, 31}; EXCL(bits, 4); INCL(bits, 7);
		ASSERT(bits = {1, 2, 3, 7, 31}); ASSERT(3 IN bits);
		CASE result OF
		  0: HALT(12)
		| 1..36: ASSERT((bits * {2, 4, 31}) = {2, 31})
		ELSE HALT(13)
		END;
		b[0] := 20; b[1] := -1; b[2] := 4;
		HostSort.Sort(SYSTEM.VAL(SYSTEM.PTR, SYSTEM.ADR(b)), LEN(b), SIZE(INTEGER), Compare);
		ASSERT((b[0] = -1) & (b[1] = 4) & (b[2] = 20));
		callback := PlusOne; ASSERT(callback # NIL); ASSERT(callback(36) = 37);
		callback := NIL; ASSERT(callback = NIL);
		fraction := HostMath.Split(HostMath.Root(81.0), exponent);
		ASSERT((fraction = 0.5625) & (exponent = 4));
		short := 1.5;
		ASSERT(short * 2.0 = 3.0);
		ASSERT(ENTIER(-fraction) = -1);
		input[0] := 0C5X; input[1] := 091X;
		Utf.Utf8ToString(input, wide, result);
		ASSERT((result = 0) & (wide[0] = 0151X) & (wide[1] = 0X));
		Utf.StringToUtf8(wide, output, result);
		ASSERT((result = 0) & (output[0] = input[0]) & (output[1] = input[1]));
		wide := "Kő"; ASSERT((wide[0] = "K") & (wide[1] = 0151X) & (wide[2] = 0X));
		Utf.StringToUtf8("Kő", output, result);
		ASSERT((result = 0) & (output[0] = 04BX) & (output[1] = 0C5X) & (output[2] = 091X));
		input[0] := 0C0X; input[1] := 020X;
		Utf.Utf8ToString(input, wide, result);
		ASSERT((result = 2) & (wide[0] = 0C0X) & (wide[1] = 020X) & (wide[2] = 0X));
		RETURN 37
	END Main;
END Backend.
