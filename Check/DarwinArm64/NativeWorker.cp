MODULE NativeWorker;
	IMPORT C := NativeCounter;
	VAR value: INTEGER;
	PROCEDURE Main* (): INTEGER;
	BEGIN RETURN value END Main;
	PROCEDURE Tick*;
		VAR n: INTEGER;
	BEGIN n := 1; value := C.Step(n); ASSERT(value = n) END Tick;
BEGIN Tick
CLOSE Tick
END NativeWorker.
