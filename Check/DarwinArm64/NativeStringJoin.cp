MODULE NativeStringJoin;
(* String assignment of "+" chains, "$" views passed to fixed-array and open
   array formals, and floating-point MIN/MAX. Overflow of the destination
   must trap with 202, never write beyond the array. *)
	TYPE Str = ARRAY 16 OF CHAR;
	VAR g: ARRAY 32 OF CHAR;

	PROCEDURE Len(IN a: ARRAY OF CHAR): INTEGER; BEGIN RETURN LEN(a$) END Len;
	PROCEDURE Value(a: Str): INTEGER; BEGIN a[0] := "Z"; RETURN LEN(a$) END Value;
	PROCEDURE Borrow(IN a: Str): INTEGER; BEGIN RETURN LEN(a$) END Borrow;
	PROCEDURE Forward(name: ARRAY OF CHAR): INTEGER; BEGIN RETURN Value(name$) END Forward;

	PROCEDURE Big (n: INTEGER): INTEGER;
		(* A 40000 byte local exceeds the old 30000 byte frame limit. *)
		VAR a: ARRAY 10000 OF INTEGER; i, sum: INTEGER;
	BEGIN
		FOR i := 0 TO LEN(a) - 1 DO a[i] := i END;
		sum := 0; FOR i := 0 TO LEN(a) - 1 DO INC(sum, a[i] MOD 7) END;
		IF n > 0 THEN sum := sum + Big(n - 1) END;
		RETURN sum
	END Big;

	PROCEDURE Run*;
		VAR s, u: ARRAY 32 OF CHAR; w: ARRAY 16 OF CHAR; n: ARRAY 12 OF SHORTCHAR; x, y: REAL;
	BEGIN
		s := "abc"; u := "xyz";
		s := s + "-" + u; ASSERT(s = "abc-xyz", 100);
		s := s + " (0000)"; ASSERT(s = "abc-xyz (0000)", 101);
		w := "x" + s$; ASSERT(w = "xabc-xyz (0000)", 102);
		u := "" + ""; ASSERT(u = "", 103);
		g := u + "a" + "b" + s$; ASSERT(LEN(g$) = 16, 104);
		s := "é" + "ű" + u; ASSERT(s[1] = 0171X, 105);
		n := "ab" + "cd"; ASSERT(n = "abcd", 106);
		ASSERT(Len("a" + s$) = 3, 107);
		s := "hello";
		ASSERT(Value(s$) = 5, 108); ASSERT(s = "hello", 109);
		ASSERT(Borrow(s$) = 5, 110); ASSERT(Forward(s$) = 5, 111);
		ASSERT(Value("p" + s$) = 6, 112);
		ASSERT(Big(0) = 29994, 117); ASSERT(Big(50) = 51 * 29994, 118);
		x := 2.5; y := 7.0;
		ASSERT(MIN(x, y) = 2.5, 113); ASSERT(MAX(x, y) = 7.0, 114);
		ASSERT(MIN(x * 4 + 0.5, 3.0) = 3.0, 115); ASSERT(MAX(-x, -y) = -2.5, 116)
	END Run;

	PROCEDURE BadJoin*;
		VAR w: ARRAY 8 OF CHAR; s: ARRAY 32 OF CHAR;
	BEGIN s := "0123456789"; w := "ab" + s$
	END BadJoin;

	PROCEDURE BadView*;
		VAR s: ARRAY 32 OF CHAR;
	BEGIN s := "0123456789abcdefghij"; ASSERT(Value(s$) = 0, 1)
	END BadView;
END NativeStringJoin.
