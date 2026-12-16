MODULE DevCPLarm64;
(** AArch64 instruction encodings. CPU words are INTEGER bit patterns.
    All offsets are bytes, except PageAddress (page displacement).
    Register 31 is SP or ZR as specified by the particular instruction.
    No assembler, linker, executable memory, or host-specific code is used.
    License: The 2-Clause BSD License (see LICENSE.txt). *)

	CONST
		w32* = 32; w64* = 64;
		x0* = 0; x1* = 1; x2* = 2; x3* = 3; x4* = 4; x5* = 5; x6* = 6; x7* = 7;
		x8* = 8; x9* = 9; x10* = 10; x11* = 11; x12* = 12; x13* = 13; x14* = 14;
		x15* = 15; x16* = 16; x17* = 17; x18* = 18; x19* = 19; x20* = 20;
		x21* = 21; x22* = 22; x23* = 23; x24* = 24; x25* = 25; x26* = 26;
		x27* = 27; x28* = 28; fp* = 29; lr* = 30; sp* = 31; zr* = 31;
		eq* = 0; ne* = 1; hs* = 2; lo* = 3; mi* = 4; pl* = 5; vs* = 6; vc* = 7;
		hi* = 8; ls* = 9; ge* = 10; lt* = 11; gt* = 12; le* = 13;
		movn* = 0; movz* = 2; movk* = 3;
		and* = 0; orr* = 1; eor* = 2; ands* = 3;
		lsl* = 0; lsr* = 1; asr* = 2; ror* = 3;
		offset* = 0; preIndex* = 1; postIndex* = 2;
		fmul* = 0; fdiv* = 1; fadd* = 2; fsub* = 3; fmax* = 4; fmin* = 5;
		itemConst* = 0; itemRegister* = 1; itemMemory* = 2;
		maxBranch* = 134217724; minBranch* = -134217728;
		maxCondBranch* = 1048572; minCondBranch* = -1048576;

	TYPE
		Register* = INTEGER;
		Word* = INTEGER;
		Item* = RECORD
			mode*, bytes*, reg*, displacement*: INTEGER;
			floating*, signed*: BOOLEAN;
			value*: LONGINT
		END;

	PROCEDURE ItemSize (bytes: INTEGER; floating: BOOLEAN);
	BEGIN
		ASSERT((bytes = 1) OR (bytes = 2) OR (bytes = 4) OR (bytes = 8), 20);
		ASSERT(~floating OR (bytes = 4) OR (bytes = 8), 20)
	END ItemSize;

	PROCEDURE Constant* (value: LONGINT; bytes: INTEGER; floating, signed: BOOLEAN; OUT x: Item);
	(* For floating-point constants, value is the raw IEEE bit pattern. *)
	BEGIN
		ItemSize(bytes, floating);
		x.mode := itemConst; x.bytes := bytes; x.reg := -1; x.displacement := 0;
		x.floating := floating; x.signed := signed; x.value := value
	END Constant;

	PROCEDURE RegisterItem* (reg, bytes: INTEGER; floating, signed: BOOLEAN; OUT x: Item);
	BEGIN
		ItemSize(bytes, floating); ASSERT((reg >= 0) & (reg <= 31), 20);
		ASSERT(floating OR (reg # sp), 20);
		x.mode := itemRegister; x.bytes := bytes; x.reg := reg; x.displacement := 0;
		x.floating := floating; x.signed := signed; x.value := 0
	END RegisterItem;

	PROCEDURE MemoryItem* (base, displacement, bytes: INTEGER; floating, signed: BOOLEAN; OUT x: Item);
	BEGIN
		ItemSize(bytes, floating); ASSERT((base >= 0) & (base <= 31), 20);
		x.mode := itemMemory; x.bytes := bytes; x.reg := base; x.displacement := displacement;
		x.floating := floating; x.signed := signed; x.value := 0
	END MemoryItem;

	PROCEDURE Unsigned* (word: Word): LONGINT;
	BEGIN RETURN LONG(word) MOD 100000000L
	END Unsigned;

	PROCEDURE Bits* (word: LONGINT): Word;
	BEGIN
		ASSERT((word >= 0) & (word < 100000000L), 20);
		IF word >= 80000000L THEN word := word - 100000000L END;
		RETURN SHORT(word)
	END Bits;

	PROCEDURE Reg (r: Register);
	BEGIN ASSERT((r >= 0) & (r <= 31), 20)
	END Reg;

	PROCEDURE Width (width: INTEGER): LONGINT;
	BEGIN
		ASSERT((width = w32) OR (width = w64), 20);
		IF width = w64 THEN RETURN 80000000L ELSE RETURN 0 END
	END Width;

	PROCEDURE Flag (on: BOOLEAN; mask: LONGINT): LONGINT;
	BEGIN IF on THEN RETURN mask ELSE RETURN 0 END
	END Flag;

	PROCEDURE SignedField (value: LONGINT; bits: INTEGER): LONGINT;
		VAR limit: LONGINT;
	BEGIN
		limit := ASH(1L, bits - 1);
		ASSERT((value >= -limit) & (value < limit), 20);
		RETURN value MOD (2 * limit)
	END SignedField;

	PROCEDURE Scaled (delta, scale, bits: INTEGER): LONGINT;
	BEGIN
		ASSERT(delta MOD scale = 0, 20);
		RETURN SignedField(delta DIV scale, bits)
	END Scaled;

	PROCEDURE Invert* (condition: INTEGER): INTEGER;
	BEGIN
		ASSERT((condition >= eq) & (condition <= le), 20);
		RETURN condition + 1 - 2 * (condition MOD 2)
	END Invert;

	PROCEDURE MoveWide* (width, kind, rd, immediate, shift: INTEGER): Word;
	BEGIN
		Reg(rd); ASSERT((kind = movn) OR (kind = movz) OR (kind = movk), 20);
		ASSERT((immediate >= 0) & (immediate < 65536), 20);
		ASSERT((shift >= 0) & (shift < width) & (shift MOD 16 = 0), 20);
		RETURN Bits(12800000L + Width(width) + LONG(kind) * 20000000L +
			LONG(shift DIV 16) * 200000L + LONG(immediate) * 32 + rd)
	END MoveWide;

	PROCEDURE AddSubImm* (width: INTEGER; sub, flags: BOOLEAN; rd, rn, immediate, shift: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn);
		ASSERT((immediate >= 0) & (immediate < 4096), 20);
		ASSERT((shift = 0) OR (shift = 12), 20);
		RETURN Bits(11000000L + Width(width) + Flag(sub, 40000000L) +
			Flag(flags, 20000000L) + Flag(shift = 12, 400000L) +
			LONG(immediate) * 1024 + rn * 32 + rd)
	END AddSubImm;

	PROCEDURE AddSubReg* (width: INTEGER; sub, flags: BOOLEAN; rd, rn, rm, shift, amount: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn); Reg(rm);
		ASSERT((shift >= lsl) & (shift <= asr), 20);
		ASSERT((amount >= 0) & (amount < width), 20);
		RETURN Bits(0B000000L + Width(width) + Flag(sub, 40000000L) +
			Flag(flags, 20000000L) + LONG(shift) * 400000L +
			rm * 65536 + amount * 1024 + rn * 32 + rd)
	END AddSubReg;

	PROCEDURE LogicalReg* (width, kind: INTEGER; negate: BOOLEAN; rd, rn, rm, shift, amount: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn); Reg(rm);
		ASSERT((kind >= and) & (kind <= ands) & (shift >= lsl) & (shift <= ror), 20);
		ASSERT((amount >= 0) & (amount < width), 20);
		RETURN Bits(0A000000L + Width(width) + LONG(kind) * 20000000L +
			LONG(shift) * 400000L + Flag(negate, 200000L) +
			rm * 65536 + amount * 1024 + rn * 32 + rd)
	END LogicalReg;

	PROCEDURE ShiftImm* (width, kind, rd, rn, amount: INTEGER): Word;
		VAR r, s: INTEGER; base: LONGINT;
	BEGIN
		Reg(rd); Reg(rn);
		ASSERT((amount >= 0) & (amount < width), 20);
		ASSERT((kind >= lsl) & (kind <= asr), 20);
		IF kind = asr THEN base := 13000000L ELSE base := 53000000L END;
		IF kind = lsl THEN r := (-amount) MOD width; s := width - 1 - amount
		ELSE r := amount; s := width - 1
		END;
		RETURN Bits(base + Width(width) + Flag(width = w64, 400000L) +
			r * 65536 + s * 1024 + rn * 32 + rd)
	END ShiftImm;

	PROCEDURE AddExtended* (sub, flags: BOOLEAN; rd, rn, rm: INTEGER): Word;
	(* 64-bit ADD/SUB extended register, UXTX #0; Rn may be SP. *)
	BEGIN
		Reg(rd); Reg(rn); Reg(rm);
		RETURN Bits(8B206000L + Flag(sub, 40000000L) + Flag(flags, 20000000L) +
			rm * 65536 + rn * 32 + rd)
	END AddExtended;

	PROCEDURE SignExtend* (width, fromBits, rd, rn: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn); ASSERT((fromBits = 8) OR (fromBits = 16) OR (fromBits = 32), 20);
		ASSERT(fromBits <= width, 20);
		RETURN Bits(13000000L + Width(width) + Flag(width = w64, 400000L) +
			(fromBits - 1) * 1024 + rn * 32 + rd)
	END SignExtend;

	PROCEDURE ZeroExtend* (width, fromBits, rd, rn: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn); ASSERT((fromBits = 8) OR (fromBits = 16) OR (fromBits = 32), 20);
		ASSERT(fromBits <= width, 20);
		RETURN Bits(53000000L + Width(width) + Flag(width = w64, 400000L) +
			(fromBits - 1) * 1024 + rn * 32 + rd)
	END ZeroExtend;

	PROCEDURE ShiftReg* (width, kind, rd, rn, rm: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn); Reg(rm); ASSERT((kind >= lsl) & (kind <= ror), 20);
		RETURN Bits(1AC02000L + Width(width) + kind * 1024 + rm * 65536 + rn * 32 + rd)
	END ShiftReg;

	PROCEDURE MulLong* (signed, sub: BOOLEAN; rd, rn, rm, ra: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn); Reg(rm); Reg(ra);
		RETURN Bits(9B200000L + Flag(~signed, 800000L) + Flag(sub, 8000L) +
			rm * 65536 + ra * 1024 + rn * 32 + rd)
	END MulLong;

	PROCEDURE MulAdd* (width: INTEGER; sub: BOOLEAN; rd, rn, rm, ra: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn); Reg(rm); Reg(ra);
		RETURN Bits(1B000000L + Width(width) + Flag(sub, 8000L) +
			rm * 65536 + ra * 1024 + rn * 32 + rd)
	END MulAdd;

	PROCEDURE MulHigh* (signed: BOOLEAN; rd, rn, rm: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn); Reg(rm);
		RETURN Bits(9B407C00L + Flag(~signed, 800000L) + rm * 65536 + rn * 32 + rd)
	END MulHigh;

	PROCEDURE Divide* (width: INTEGER; signed: BOOLEAN; rd, rn, rm: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn); Reg(rm);
		RETURN Bits(1AC00800L + Width(width) + Flag(signed, 400L) + rm * 65536 + rn * 32 + rd)
	END Divide;

	PROCEDURE Select* (width, rd, rn, rm, condition: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn); Reg(rm); ASSERT((condition >= eq) & (condition <= le), 20);
		RETURN Bits(1A800000L + Width(width) + rm * 65536 + condition * 4096 + rn * 32 + rd)
	END Select;

	PROCEDURE SizeCode (bytes: INTEGER): INTEGER;
	BEGIN
		CASE bytes OF 1: RETURN 0 | 2: RETURN 1 | 4: RETURN 2 | 8: RETURN 3
		ELSE ASSERT(FALSE, 20); RETURN 0
		END
	END SizeCode;

	PROCEDURE LoadStore* (load, floating: BOOLEAN; bytes, rt, rn, displacement: INTEGER): Word;
		VAR size: INTEGER;
	BEGIN
		Reg(rt); Reg(rn); size := SizeCode(bytes);
		ASSERT(~floating OR (bytes = 4) OR (bytes = 8), 20);
		ASSERT((displacement >= 0) & (displacement MOD bytes = 0) &
			(displacement DIV bytes < 4096), 20);
		RETURN Bits(39000000L + LONG(size) * 40000000L + Flag(floating, 4000000L) +
			Flag(load, 400000L) + LONG(displacement DIV bytes) * 1024 + rn * 32 + rt)
	END LoadStore;

	PROCEDURE Unscaled* (load, floating: BOOLEAN; bytes, rt, rn, displacement: INTEGER): Word;
		VAR size: INTEGER;
	BEGIN
		Reg(rt); Reg(rn); size := SizeCode(bytes);
		ASSERT(~floating OR (bytes = 4) OR (bytes = 8), 20);
		RETURN Bits(38000000L + LONG(size) * 40000000L + Flag(floating, 4000000L) +
			Flag(load, 400000L) + SignedField(displacement, 9) * 4096 + rn * 32 + rt)
	END Unscaled;

	PROCEDURE SignedLoad* (width, bytes, rt, rn, displacement: INTEGER; unscaled: BOOLEAN): Word;
		VAR base, imm: LONGINT;
	BEGIN
		Reg(rt); Reg(rn); ASSERT((width = w32) OR (width = w64), 20);
		ASSERT((bytes = 1) OR (bytes = 2) OR (bytes = 4) & (width = w64), 20);
		IF unscaled THEN base := 38800000L; imm := SignedField(displacement, 9) * 4096
		ELSE
			ASSERT((displacement >= 0) & (displacement MOD bytes = 0) &
				(displacement DIV bytes < 4096), 20);
			base := 39800000L; imm := LONG(displacement DIV bytes) * 1024
		END;
		RETURN Bits(base + LONG(SizeCode(bytes)) * 40000000L + Flag(width = w32, 400000L) +
			imm + rn * 32 + rt)
	END SignedLoad;

	PROCEDURE Pair* (load, floating: BOOLEAN; bytes, rt, rt2, rn, displacement, mode: INTEGER): Word;
		VAR base: LONGINT;
	BEGIN
		Reg(rt); Reg(rt2); Reg(rn);
		ASSERT((bytes = 4) OR (bytes = 8), 20);
		ASSERT(~load OR (rt # rt2), 20);
		IF mode # offset THEN ASSERT(floating OR (rn = sp) OR ((rn # rt) & (rn # rt2)), 20) END;
		CASE mode OF offset: base := 29000000L | preIndex: base := 29800000L
		| postIndex: base := 28800000L
		ELSE ASSERT(FALSE, 20); base := 0
		END;
		IF floating THEN base := base + 4000000L + Flag(bytes = 8, 40000000L)
		ELSE base := base + Flag(bytes = 8, 80000000L)
		END;
		RETURN Bits(base + Flag(load, 400000L) +
			Scaled(displacement, bytes, 7) * 32768 + rt2 * 1024 + rn * 32 + rt)
	END Pair;

	PROCEDURE Branch* (link: BOOLEAN; displacement: INTEGER): Word;
	BEGIN RETURN Bits(14000000L + Flag(link, 80000000L) + Scaled(displacement, 4, 26))
	END Branch;

	PROCEDURE CondBranch* (condition, displacement: INTEGER): Word;
	BEGIN
		ASSERT((condition >= eq) & (condition <= le), 20);
		RETURN Bits(54000000L + Scaled(displacement, 4, 19) * 32 + condition)
	END CondBranch;

	PROCEDURE CompareBranch* (width: INTEGER; nonzero: BOOLEAN; rt, displacement: INTEGER): Word;
	BEGIN
		Reg(rt);
		RETURN Bits(34000000L + Width(width) + Flag(nonzero, 1000000L) +
			Scaled(displacement, 4, 19) * 32 + rt)
	END CompareBranch;

	PROCEDURE BranchReg* (link: BOOLEAN; rn: INTEGER): Word;
	BEGIN
		Reg(rn); ASSERT(rn # zr, 20);
		RETURN Bits(0D61F0000L + Flag(link, 200000L) + rn * 32)
	END BranchReg;

	PROCEDURE Return* (rn: INTEGER): Word;
	BEGIN Reg(rn); ASSERT(rn # zr, 20); RETURN Bits(0D65F0000L + rn * 32)
	END Return;

	PROCEDURE Address (page: BOOLEAN; rd, delta: INTEGER): Word;
		VAR imm: LONGINT;
	BEGIN
		Reg(rd); imm := SignedField(delta, 21);
		RETURN Bits(10000000L + Flag(page, 80000000L) +
			(imm MOD 4) * 20000000L + (imm DIV 4) * 32 + rd)
	END Address;

	PROCEDURE ByteAddress* (rd, displacement: INTEGER): Word;
	BEGIN RETURN Address(FALSE, rd, displacement)
	END ByteAddress;

	PROCEDURE PageAddress* (rd, pages: INTEGER): Word;
	BEGIN RETURN Address(TRUE, rd, pages)
	END PageAddress;

	PROCEDURE Literal* (floating: BOOLEAN; bytes, rt, displacement: INTEGER): Word;
	BEGIN
		Reg(rt); ASSERT((bytes = 4) OR (bytes = 8), 20);
		RETURN Bits(18000000L + Flag(floating, 4000000L) + Flag(bytes = 8, 40000000L) +
			Scaled(displacement, 4, 19) * 32 + rt)
	END Literal;

	PROCEDURE FloatWidth (width: INTEGER): LONGINT;
	BEGIN
		ASSERT((width = w32) OR (width = w64), 20);
		RETURN Flag(width = w64, 400000L)
	END FloatWidth;

	PROCEDURE FloatBinary* (width, kind, rd, rn, rm: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn); Reg(rm); ASSERT((kind >= fmul) & (kind <= fmin), 20);
		RETURN Bits(1E200800L + FloatWidth(width) + kind * 4096 +
			rm * 65536 + rn * 32 + rd)
	END FloatBinary;

	PROCEDURE FloatCompare* (width, rn, rm: INTEGER): Word;
	BEGIN Reg(rn); Reg(rm); RETURN Bits(1E202000L + FloatWidth(width) + rm * 65536 + rn * 32)
	END FloatCompare;

	PROCEDURE FloatMove* (width, rd, rn: INTEGER): Word;
	BEGIN Reg(rd); Reg(rn); RETURN Bits(1E204000L + FloatWidth(width) + rn * 32 + rd)
	END FloatMove;

	PROCEDURE FloatConvert* (toFloat: BOOLEAN; intWidth, fpWidth, rd, rn: INTEGER): Word;
		VAR base: LONGINT;
	BEGIN
		Reg(rd); Reg(rn);
		IF toFloat THEN base := 1E220000L ELSE base := 1E380000L END;
		RETURN Bits(base + Width(intWidth) + FloatWidth(fpWidth) + rn * 32 + rd)
	END FloatConvert;

	PROCEDURE FloatBits* (toFloat: BOOLEAN; width, rd, rn: INTEGER): Word;
	BEGIN
		Reg(rd); Reg(rn);
		RETURN Bits(1E260000L + Width(width) + FloatWidth(width) + Flag(toFloat, 10000L) + rn * 32 + rd)
	END FloatBits;

	PROCEDURE FloatRound* (width: INTEGER; floor: BOOLEAN; rd, rn: INTEGER): Word;
		VAR base: LONGINT;
	BEGIN
		Reg(rd); Reg(rn);
		IF floor THEN base := 1E254000L ELSE base := 1E25C000L END;
		RETURN Bits(base + FloatWidth(width) + rn * 32 + rd)
	END FloatRound;

	PROCEDURE FloatResize* (toDouble: BOOLEAN; rd, rn: INTEGER): Word;
		VAR base: LONGINT;
	BEGIN
		Reg(rd); Reg(rn);
		IF toDouble THEN base := 1E22C000L ELSE base := 1E624000L END;
		RETURN Bits(base + rn * 32 + rd)
	END FloatResize;

	PROCEDURE Trap* (number: INTEGER): Word;
	BEGIN
		ASSERT((number >= 0) & (number < 65536), 20);
		RETURN Bits(0D4200000L + number * 32)
	END Trap;

	PROCEDURE Nop* (): Word;
	BEGIN RETURN Bits(0D503201FL)
	END Nop;

	PROCEDURE Svc* (number: INTEGER): Word;
	BEGIN
		ASSERT((number >= 0) & (number < 65536), 20);
		RETURN Bits(0D4000001L + number * 32)
	END Svc;
END DevCPLarm64.
