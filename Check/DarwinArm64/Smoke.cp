MODULE Arm64Smoke;

	VAR seed, total: INTEGER; wide: LONGINT;

	PROCEDURE Step (VAR n: INTEGER; by: INTEGER);
	BEGIN INC(n, by)
	END Step;

	PROCEDURE Next (): INTEGER;
	BEGIN INC(total); RETURN total
	END Next;

	PROCEDURE Pair (x, y: INTEGER): INTEGER;
	BEGIN RETURN x * 10 + y
	END Pair;

	PROCEDURE Recurse (n: INTEGER): INTEGER;
	BEGIN
		IF n = 0 THEN RETURN 1 ELSE RETURN n * Recurse(n - 1) END
	END Recurse;

	PROCEDURE Main* (): INTEGER;
		VAR x, y: INTEGER; active: BOOLEAN;
	BEGIN
		x := seed; y := Pair(Next(), Next());
		ASSERT(y = 12);
		ASSERT(Recurse(5) = 120);
		active := FALSE;
		IF active & (Next() = 0) THEN RETURN 1 END;
		IF ~active OR (Next() = 0) THEN ASSERT(total = 2) END;
		WHILE x > 0 DO DEC(x) END;
		REPEAT Step(x, 2) UNTIL x = 10;
		LOOP
			WHILE x > 0 DO EXIT END;
			RETURN 2
		END;
		ASSERT(((-7) DIV seed = -3) & ((-7) MOD seed = 2));
		y := -seed;
		ASSERT((7 DIV y = -3) & (7 MOD y = -2));
		ASSERT(((-7) DIV y = 2) & ((-7) MOD y = -1));
		ASSERT(wide + LONG(x) = 10000000AL);
		RETURN 37
	END Main;

BEGIN
	seed := 3;
	wide := 100000000L
CLOSE
	ASSERT(total = 2)
END Arm64Smoke.
