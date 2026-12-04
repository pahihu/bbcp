MODULE Math;
	(* Darwin implementation of the BlackBox Math interface. *)
	IMPORT SYSTEM, C := DarwinMathLib, K := DarwinKernelLib;

	PROCEDURE IsNaN* (x: REAL): BOOLEAN;
		VAR hi: SET; lo: INTEGER;
	BEGIN
		SYSTEM.GET(SYSTEM.ADR(x) + 4, hi);
		SYSTEM.GET(SYSTEM.ADR(x), lo);
		RETURN (hi * {20..30} = {20..30}) & ((hi * {0..19} # {}) OR (lo # 0))
	END IsNaN;

	PROCEDURE Pi* (): REAL;
	BEGIN
		RETURN 3.1415926535897932384626433832795
	END Pi;

	PROCEDURE Eps* (): REAL;
	BEGIN
		RETURN 2.22044604925031308085E-16
	END Eps;

	PROCEDURE Sqrt* (x: REAL): REAL;
	BEGIN
		IF ~((x >= 0.0) OR IsNaN(x)) THEN K.Raise(143, 0) END;
		RETURN C.Sqrt(x)
	END Sqrt;

	PROCEDURE Exp* (x: REAL): REAL;
	BEGIN
		RETURN C.Exp(x)
	END Exp;

	PROCEDURE Ln* (x: REAL): REAL;
	BEGIN
		IF ~((x >= 0.0) OR IsNaN(x)) THEN K.Raise(143, 0) END;
		RETURN C.Ln(x)
	END Ln;

	PROCEDURE Log* (x: REAL): REAL;
	BEGIN
		IF ~((x >= 0.0) OR IsNaN(x)) THEN K.Raise(143, 0) END;
		RETURN C.Log(x)
	END Log;

	PROCEDURE Power* (x, y: REAL): REAL;
	BEGIN
		ASSERT(x >= 0.0, 20);
		ASSERT((x # 0.0) OR (y # 0.0), 21);
		ASSERT((x # INF) OR (y # 0.0), 22);
		ASSERT((x # 1.0) OR (ABS(y) # INF), 23);
		IF IsNaN(y) THEN RETURN y END;
		(* The original logarithmic definition treats both zeros alike. *)
		IF x = 0.0 THEN x := 0.0 END;
		RETURN C.Power(x, y)
	END Power;

	PROCEDURE Sin* (x: REAL): REAL;
	BEGIN
		IF ABS(x) = INF THEN K.Raise(143, 0) END;
		IF ABS(x) >= 9223372036854775808.0 THEN RETURN 0.0 END;
		RETURN C.Sin(x)
	END Sin;

	PROCEDURE Cos* (x: REAL): REAL;
	BEGIN
		IF ABS(x) = INF THEN K.Raise(143, 0) END;
		IF ABS(x) >= 9223372036854775808.0 THEN RETURN 1.0 END;
		RETURN C.Cos(x)
	END Cos;

	PROCEDURE Tan* (x: REAL): REAL;
	BEGIN
		IF ABS(x) = INF THEN K.Raise(143, 0) END;
		IF ABS(x) >= 9223372036854775808.0 THEN RETURN 0.0 END;
		RETURN C.Tan(x)
	END Tan;

	PROCEDURE ArcSin* (x: REAL): REAL;
	BEGIN
		IF ~((ABS(x) <= 1.0) OR IsNaN(x)) THEN K.Raise(143, 0) END;
		RETURN C.ArcSin(x)
	END ArcSin;

	PROCEDURE ArcCos* (x: REAL): REAL;
	BEGIN
		IF ~((ABS(x) <= 1.0) OR IsNaN(x)) THEN K.Raise(143, 0) END;
		RETURN C.ArcCos(x)
	END ArcCos;

	PROCEDURE ArcTan* (x: REAL): REAL;
	BEGIN
		RETURN C.ArcTan(x)
	END ArcTan;

	PROCEDURE ArcTan2* (y, x: REAL): REAL;
	BEGIN
		RETURN C.ArcTan2(y, x)
	END ArcTan2;

	PROCEDURE Sinh* (x: REAL): REAL;
	BEGIN
		RETURN C.Sinh(x)
	END Sinh;

	PROCEDURE Cosh* (x: REAL): REAL;
	BEGIN
		RETURN C.Cosh(x)
	END Cosh;

	PROCEDURE Tanh* (x: REAL): REAL;
	BEGIN
		RETURN C.Tanh(x)
	END Tanh;

	PROCEDURE ArcSinh* (x: REAL): REAL;
	BEGIN
		RETURN C.ArcSinh(x)
	END ArcSinh;

	PROCEDURE ArcCosh* (x: REAL): REAL;
	BEGIN
		IF ~((x >= 1.0) OR IsNaN(x)) THEN K.Raise(143, 0) END;
		RETURN C.ArcCosh(x)
	END ArcCosh;

	PROCEDURE ArcTanh* (x: REAL): REAL;
	BEGIN
		IF ~((ABS(x) <= 1.0) OR IsNaN(x)) THEN K.Raise(143, 0) END;
		RETURN C.ArcTanh(x)
	END ArcTanh;

	PROCEDURE Floor* (x: REAL): REAL;
	BEGIN
		RETURN C.Floor(x)
	END Floor;

	PROCEDURE Ceiling* (x: REAL): REAL;
	BEGIN
		RETURN C.Ceiling(x)
	END Ceiling;

	PROCEDURE Trunc* (x: REAL): REAL;
	BEGIN
		RETURN C.Trunc(x)
	END Trunc;

	PROCEDURE CopySign* (x, y: REAL): REAL;
	BEGIN
		RETURN C.CopySign(x, y)
	END CopySign;

	PROCEDURE IntPower* (x: REAL; n: INTEGER): REAL;
		VAR p: LONGINT; value: REAL;
	BEGIN
		p := LONG(n); value := 1.0;
		IF p < 0 THEN x := 1.0 / x; p := -p END;
		WHILE p > 0 DO
			IF ODD(p) THEN value := value * x END;
			p := p DIV 2; IF p > 0 THEN x := x * x END
		END;
		RETURN value
	END IntPower;

	PROCEDURE SinCos* (x: REAL; OUT s, c: REAL);
	BEGIN
		s := Sin(x); c := Cos(x)
	END SinCos;

	PROCEDURE Round* (x: REAL): REAL;
		VAR f: REAL;
	BEGIN
		IF (ABS(x) = INF) OR IsNaN(x) OR (x = 0.0) THEN RETURN x END;
		f := Floor(x);
		IF x - f >= 0.5 THEN
			IF f = -1.0 THEN RETURN CopySign(0.0, x) END;
			RETURN f + 1.0
		END;
		RETURN f
	END Round;

	PROCEDURE Frac* (x: REAL): REAL;
	BEGIN
		IF ABS(x) = INF THEN K.Raise(143, 0) END; RETURN x - Trunc(x)
	END Frac;

	PROCEDURE Mod1* (x: REAL): REAL;
	BEGIN
		IF ABS(x) = INF THEN K.Raise(143, 0) END; RETURN x - Floor(x)
	END Mod1;

	PROCEDURE Sign* (x: REAL): REAL;
	BEGIN
		IF x = 0.0 THEN RETURN x END; RETURN CopySign(1.0, x)
	END Sign;

	PROCEDURE SignBit* (x: REAL): BOOLEAN;
	BEGIN
		RETURN CopySign(1.0, x) < 0.0
	END SignBit;

	PROCEDURE Mantissa* (x: REAL): REAL;
		VAR exponent: INTEGER;
	BEGIN
		IF IsNaN(x) THEN RETURN CopySign(1.5, x) END;
		IF ABS(x) = INF THEN RETURN CopySign(1.0, x) END;
		IF x = 0.0 THEN RETURN x END;
		RETURN C.Split(x, exponent) * 2.0
	END Mantissa;

	PROCEDURE Exponent* (x: REAL): INTEGER;
		VAR mantissa: REAL; exponent: INTEGER;
	BEGIN
		IF IsNaN(x) OR (ABS(x) = INF) THEN RETURN MAX(INTEGER) END;
		IF x = 0.0 THEN RETURN 0 END;
		mantissa := C.Split(x, exponent); RETURN exponent - 1
	END Exponent;

	PROCEDURE Real* (m: REAL; e: INTEGER): REAL;
		VAR s: SET;
	BEGIN
		IF m = 0.0 THEN RETURN m END;
		ASSERT(~IsNaN(m) & (ABS(m) >= 1.0) & (ABS(m) < 2.0), 20);
		IF e = MAX(INTEGER) THEN
			SYSTEM.GET(SYSTEM.ADR(m) + 4, s);
			SYSTEM.PUT(SYSTEM.ADR(m) + 4, s + {20..30});
			RETURN m
		END;
		RETURN C.Scale(m, e)
	END Real;

END Math.
