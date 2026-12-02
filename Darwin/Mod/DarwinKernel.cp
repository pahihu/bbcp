MODULE DarwinKernel;
	IMPORT SYSTEM, Host := DarwinKernelLib;

	CONST
		void* = 0; int8* = 1; uint8* = 2; int16* = 3; uint16* = 4;
		int32* = 5; uint32* = 6; int64* = 7; pointer* = 8; float* = 9; double* = 10;

	PROCEDURE InitFpu* (): BOOLEAN;
	BEGIN RETURN Host.InitFpu() # 0
	END InitFpu;

	PROCEDURE StackBounds* (OUT low, high: SYSTEM.ADDRESS): BOOLEAN;
	BEGIN RETURN Host.StackBounds(low, high) # 0
	END StackBounds;

	PROCEDURE Erase* (address: SYSTEM.ADDRESS; words: INTEGER);
		VAR i, zero: INTEGER;
	BEGIN
		ASSERT(words >= 0);
		i := 0; zero := 0;
		WHILE i < words DO
			SYSTEM.PUT(address, zero);
			INC(address, SIZE(INTEGER)); INC(i)
		END
	END Erase;

	PROCEDURE NextBlock* (block, tag, last: SYSTEM.ADDRESS): SYSTEM.ADDRESS;
		VAR size: INTEGER; stride: LONGINT;
	BEGIN
		SYSTEM.GET(tag DIV 4 * 4, size);
		ASSERT(size >= 0); stride := LONG(size);
		IF ODD(tag DIV 2) THEN INC(stride, last - (block + SIZE(SYSTEM.ADDRESS))) END;
		ASSERT(stride >= 0);
		stride := (stride + 23) DIV 16 * 16;
		IF stride < 32 THEN stride := 32 END;
		RETURN block + stride
	END NextBlock;

	PROCEDURE Call* (target: SYSTEM.ADDRESS; resultKind: INTEGER;
		IN kinds: ARRAY OF INTEGER; IN values: ARRAY OF LONGINT;
		count: INTEGER; OUT result: LONGINT): BOOLEAN;
		VAR kt, vt: SYSTEM.ADDRESS;
	BEGIN
		IF (count < 0) OR (count > LEN(kinds)) OR (count > LEN(values)) THEN RETURN FALSE END;
		kt := 0; vt := 0;
		IF count > 0 THEN kt := SYSTEM.ADR(kinds[0]); vt := SYSTEM.ADR(values[0]) END;
		RETURN Host.NativeCall(target, resultKind, kt, vt, count, result) # 0
	END Call;
	(* Kernel.Signature and flattened Meta parameters. SignatureBytes is
	   the available descriptor extent, not the length of the parameter array. *)
	PROCEDURE CallSignature* (target, signature: SYSTEM.ADDRESS; signatureBytes: INTEGER;
		IN values: ARRAY OF LONGINT; count: INTEGER; OUT result: LONGINT): BOOLEAN;
		VAR vt: SYSTEM.ADDRESS;
	BEGIN
		IF (count < 0) OR (count > LEN(values)) THEN RETURN FALSE END;
		vt := 0;
		IF count > 0 THEN vt := SYSTEM.ADR(values[0]) END;
		RETURN Host.SignatureCall(target, signature, signatureBytes, vt, count, result) # 0
	END CallSignature;
END DarwinKernel.
