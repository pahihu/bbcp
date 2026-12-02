MODULE NativeCounter;
	VAR counter: INTEGER;
	PROCEDURE Step* (VAR n: INTEGER): INTEGER;
	BEGIN INC(counter, n); n := counter; RETURN counter END Step;
BEGIN counter := 40
END NativeCounter.
