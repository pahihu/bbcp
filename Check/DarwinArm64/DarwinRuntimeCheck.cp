MODULE DarwinRuntimeCheck;
	IMPORT SYSTEM, Kernel := DarwinKernel, Math, SMath, Dates;

	TYPE Clock = POINTER TO RECORD (Dates.Hook) END;

	PROCEDURE (h: Clock) GetTime* (OUT d: Dates.Date; OUT t: Dates.Time);
	BEGIN
		d.year := 2000; d.month := 2; d.day := 29;
		t.hour := 12; t.minute := 34; t.second := 56
	END GetTime;

	PROCEDURE (h: Clock) GetUTCTime* (OUT d: Dates.Date; OUT t: Dates.Time);
	BEGIN h.GetTime(d, t)
	END GetUTCTime;

	PROCEDURE (h: Clock) GetUTCBias* (OUT bias: INTEGER);
	BEGIN bias := 0
	END GetUTCBias;

	PROCEDURE (h: Clock) DateToString* (d: Dates.Date; format: INTEGER; OUT str: ARRAY OF CHAR);
	BEGIN
		str[0] := CHR(d.day + format);
		d.day := 1;
		str[1] := 0X
	END DateToString;

	PROCEDURE (h: Clock) TimeToString* (t: Dates.Time; OUT str: ARRAY OF CHAR);
	BEGIN str[0] := CHR(t.second); str[1] := 0X
	END TimeToString;

	PROCEDURE Mixed (x: REAL; y: INTEGER; z: SHORTREAL): REAL;
	BEGIN RETURN x + y + z
	END Mixed;

	PROCEDURE IntegerReturn (): INTEGER;
	BEGIN RETURN -23
	END IntegerReturn;

	PROCEDURE Main* (): INTEGER;
		VAR x: REAL; y: SHORTREAL; n, lastSize: INTEGER; low, high, addr, result: LONGINT;
			kinds: ARRAY 3 OF INTEGER; args: ARRAY 3 OF LONGINT;
			h: Clock; d, rebuilt: Dates.Date; t: Dates.Time; formatted: ARRAY 8 OF CHAR;
	BEGIN
		ASSERT(Kernel.InitFpu());
		ASSERT(Kernel.StackBounds(low, high));
		addr := SYSTEM.ADR(lastSize);
		ASSERT((low <= addr) & (addr < high));
		lastSize := 63; n := 17;
		ASSERT(Kernel.NextBlock(1024, addr, 0) = 1104);
		ASSERT(Kernel.NextBlock(1024, addr + 2, 1040) = 1104);
		Kernel.Erase(SYSTEM.ADR(n), 1); ASSERT(n = 0);
		kinds[0] := Kernel.double; kinds[1] := Kernel.int32; kinds[2] := Kernel.float;
		x := 3.25; y := 0.75;
		SYSTEM.GET(SYSTEM.ADR(x), args[0]); args[1] := -2;
		SYSTEM.GET(SYSTEM.ADR(y), n); args[2] := LONG(n);
		ASSERT(Kernel.Call(SYSTEM.ADR(Mixed), Kernel.double, kinds, args, 3, result));
		SYSTEM.GET(SYSTEM.ADR(result), x); ASSERT(x = 2.0);
		ASSERT(Kernel.Call(SYSTEM.ADR(IntegerReturn), Kernel.int32, kinds, args, 0, result));
		ASSERT(result = -23);
		ASSERT(~Kernel.Call(0, Kernel.int32, kinds, args, 1, result));
		ASSERT(~Kernel.Call(SYSTEM.ADR(Mixed), Kernel.double, kinds, args, 4, result));
		ASSERT(Math.Sqrt(81.0) = 9.0);
		ASSERT(Math.Round(-2.5) = -2.0); ASSERT(Math.Round(2.5) = 3.0);
		ASSERT(Math.SignBit(Math.Round(-0.25)));
		ASSERT(Math.Mantissa(-12.0) = -1.5); ASSERT(Math.Exponent(-12.0) = 3);
		ASSERT(Math.Real(-1.5, 3) = -12.0);
		ASSERT(Math.SignBit(Math.CopySign(0.0, -1.0)));
		result := 7FF8000000000000L;
		SYSTEM.GET(SYSTEM.ADR(result), x);
		ASSERT(Math.IsNaN(x) & (Math.Exponent(x) = MAX(INTEGER)) & (Math.Mantissa(x) = 1.5));
		ASSERT(Math.Exponent(INF) = MAX(INTEGER)); ASSERT(Math.Real(-1.0, MAX(INTEGER)) = -INF);
		ASSERT(Math.IntPower(2.0, -4) = 0.0625);
		ASSERT(SMath.Sqrt(81.0) = 9.0); ASSERT(SMath.Eps() = 1.1920928955078125E-7);
		NEW(h); Dates.SetHook(h); Dates.GetDateTime(d, t);
		ASSERT(Dates.ValidDate(d) & Dates.ValidTime(t));
		ASSERT((d.year = 2000) & (d.month = 2) & (d.day = 29) & (t.second = 56));
		Dates.DayToDate(Dates.Day(d), rebuilt);
		ASSERT((rebuilt.year = d.year) & (rebuilt.month = d.month) & (rebuilt.day = d.day));
		Dates.DateToString(d, 1, formatted);
		ASSERT((formatted[0] = 01EX) & (d.day = 29));
		RETURN 37
	END Main;
END DarwinRuntimeCheck.
