MODULE DevCPCarm64;
(** Direct AArch64 code-generation primitives, independent of the syntax tree
    and OCF object writer. The caller supplies capacities and virtual symbol
    indices. Labels refer to byte offsets within one code buffer.
    License: The 2-Clause BSD License (see LICENSE.txt). *)

	IMPORT L := DevCPLarm64;

	CONST
		maxFrame = 1048576;
		branch26 = 0; link26 = 1; cond19 = 2; zero19 = 3; nonzero19 = 4;
		relCall26* = 1; relJump26* = 2; relPage21* = 3; relLow12* = 4;
		argGpr* = 0; argFpr* = 1; argStack* = 2;
		volatileGprs* = {9..15}; savedGprs* = {19..28};
		volatileFprs* = {16..31}; savedFprs* = {8..15};

	TYPE
		Fixup = RECORD site, target, kind, condition, width, reg: INTEGER END;
		Relocation* = RECORD
			site*, kind*, symbol*: INTEGER; (* site is byte offset; addend in bytes *)
			addend*: LONGINT
		END;
		Code* = POINTER TO RECORD
			words: POINTER TO ARRAY OF L.Word;
			labels: POINTER TO ARRAY OF INTEGER;
			fixups: POINTER TO ARRAY OF Fixup;
			relocs: POINTER TO ARRAY OF Relocation;
			n, nl, nf, nr: INTEGER;
			sealed: BOOLEAN
		END;
		Registers* = RECORD
			freeG, freeF: SET;
			usedSavedG, usedSavedF: SET
		END;
		Frame* = RECORD
			localBytes*, size*: INTEGER;
			gprs, fprs: SET;
			valid: BOOLEAN
		END;
		Value = RECORD
			used, defined, floating, root: BOOLEAN;
			bytes, reg, pins, owner: INTEGER
		END;
		Allocator* = POINTER TO RECORD
			code: Code; frame: Frame;
			values: POINTER TO ARRAY OF Value;
			base: INTEGER;
			finished: BOOLEAN
		END;
		ArgState* = RECORD
			gpr, fpr, stack: INTEGER;
			darwin, unnamed: BOOLEAN
		END;
		ArgLocation* = RECORD
			kind*, reg*, offset*, bytes*: INTEGER
		END;
		AggregateLocation* = RECORD
			location*: ArgLocation;
			bytes*, hfaCount*, hfaBytes*: INTEGER; indirect*: BOOLEAN
		END;

	PROCEDURE New* (capacity, maxLabels, maxFixups, maxRelocs: INTEGER): Code;
		VAR c: Code;
	BEGIN
		ASSERT((capacity > 0) & (capacity <= MAX(INTEGER) DIV 4), 20);
		ASSERT((maxLabels > 0) & (maxFixups > 0) & (maxRelocs > 0), 20);
		NEW(c); NEW(c.words, capacity); NEW(c.labels, maxLabels);
		NEW(c.fixups, maxFixups); NEW(c.relocs, maxRelocs);
		RETURN c
	END New;

	PROCEDURE Position* (c: Code): INTEGER;
	BEGIN ASSERT(c # NIL, 20); RETURN c.n * 4
	END Position;

	PROCEDURE Count* (c: Code): INTEGER;
	BEGIN ASSERT(c # NIL, 20); RETURN c.n
	END Count;

	PROCEDURE WordAt* (c: Code; i: INTEGER): L.Word;
	BEGIN ASSERT((i >= 0) & (i < c.n), 20); RETURN c.words[i]
	END WordAt;

	PROCEDURE Emit* (c: Code; word: L.Word);
	BEGIN
		ASSERT((c # NIL) & ~c.sealed, 20); ASSERT(c.n < LEN(c.words), 20);
		c.words[c.n] := word; INC(c.n)
	END Emit;

	PROCEDURE NewLabel* (c: Code): INTEGER;
		VAR id: INTEGER;
	BEGIN
		ASSERT(~c.sealed & (c.nl < LEN(c.labels)), 20);
		id := c.nl; INC(c.nl); c.labels[id] := -1; RETURN id
	END NewLabel;

	PROCEDURE Bind* (c: Code; label: INTEGER);
	BEGIN
		ASSERT(~c.sealed & (label >= 0) & (label < c.nl), 20);
		ASSERT(c.labels[label] = -1, 20); c.labels[label] := Position(c)
	END Bind;

	PROCEDURE Fix (c: Code; label, kind, condition, width, reg: INTEGER; word: L.Word);
	BEGIN
		ASSERT(~c.sealed & (label >= 0) & (label < c.nl), 20);
		ASSERT(c.nf < LEN(c.fixups), 20);
		c.fixups[c.nf].site := Position(c); c.fixups[c.nf].target := label;
		c.fixups[c.nf].kind := kind; c.fixups[c.nf].condition := condition;
		c.fixups[c.nf].width := width; c.fixups[c.nf].reg := reg;
		INC(c.nf); Emit(c, word)
	END Fix;

	PROCEDURE Jump* (c: Code; label: INTEGER);
	BEGIN Fix(c, label, branch26, 0, 0, 0, L.Branch(FALSE, 0))
	END Jump;

	PROCEDURE CallLabel* (c: Code; label: INTEGER);
	BEGIN Fix(c, label, link26, 0, 0, 0, L.Branch(TRUE, 0))
	END CallLabel;

	PROCEDURE JumpCond* (c: Code; condition, label: INTEGER);
	BEGIN Fix(c, label, cond19, condition, 0, 0, L.CondBranch(condition, 0))
	END JumpCond;

	PROCEDURE JumpZero* (c: Code; width, reg, label: INTEGER; nonzero: BOOLEAN);
		VAR kind: INTEGER;
	BEGIN
		IF nonzero THEN kind := nonzero19 ELSE kind := zero19 END;
		Fix(c, label, kind, 0, width, reg, L.CompareBranch(width, nonzero, reg, 0))
	END JumpZero;

	PROCEDURE Reloc (c: Code; kind, symbol: INTEGER; addend: LONGINT; word: L.Word);
	BEGIN
		ASSERT(~c.sealed & (symbol >= 0), 20); ASSERT(c.nr < LEN(c.relocs), 20);
		c.relocs[c.nr].site := Position(c); c.relocs[c.nr].kind := kind;
		c.relocs[c.nr].symbol := symbol; c.relocs[c.nr].addend := addend;
		INC(c.nr); Emit(c, word)
	END Reloc;

	PROCEDURE ExternalBranch* (c: Code; link: BOOLEAN; symbol: INTEGER; addend: LONGINT);
		VAR kind: INTEGER;
	BEGIN
		ASSERT(addend MOD 4 = 0, 20);
		IF link THEN kind := relCall26 ELSE kind := relJump26 END;
		Reloc(c, kind, symbol, addend, L.Branch(link, 0))
	END ExternalBranch;

	PROCEDURE ExternalAddress* (c: Code; rd, symbol: INTEGER; addend: LONGINT);
	BEGIN
		ASSERT((rd >= 0) & (rd < L.sp), 20);
		Reloc(c, relPage21, symbol, addend, L.PageAddress(rd, 0));
		Reloc(c, relLow12, symbol, addend, L.AddSubImm(L.w64, FALSE, FALSE, rd, rd, 0, 0))
	END ExternalAddress;

	PROCEDURE RelocCount* (c: Code): INTEGER;
	BEGIN RETURN c.nr
	END RelocCount;

	PROCEDURE GetReloc* (c: Code; i: INTEGER; OUT r: Relocation);
	BEGIN ASSERT((i >= 0) & (i < c.nr), 20); r := c.relocs[i]
	END GetReloc;

	PROCEDURE Resolve* (c: Code);
		VAR i, d: INTEGER; f: Fixup; word: L.Word;
	BEGIN
		ASSERT(~c.sealed, 20);
		FOR i := 0 TO c.nf - 1 DO
			f := c.fixups[i]; ASSERT(c.labels[f.target] >= 0, 20);
			d := c.labels[f.target] - f.site;
			CASE f.kind OF
			| branch26: word := L.Branch(FALSE, d)
			| link26: word := L.Branch(TRUE, d)
			| cond19: word := L.CondBranch(f.condition, d)
			| zero19, nonzero19: word := L.CompareBranch(f.width, f.kind = nonzero19, f.reg, d)
			ELSE ASSERT(FALSE, 20); word := 0
			END;
			c.words[f.site DIV 4] := word
		END;
		c.sealed := TRUE
	END Resolve;

	PROCEDURE Resolved* (c: Code): BOOLEAN;
	BEGIN RETURN (c # NIL) & c.sealed
	END Resolved;

	PROCEDURE Gpr (r: INTEGER);
	BEGIN ASSERT((r >= 0) & (r < L.fp) & (r # L.x18), 20)
	END Gpr;

	PROCEDURE LoadConstant* (c: Code; width, rd: INTEGER; value: LONGINT);
		VAR shift, part: INTEGER; initialized: BOOLEAN;
	BEGIN
		Gpr(rd); ASSERT((width = L.w32) OR (width = L.w64), 20);
		IF width = L.w32 THEN ASSERT((value >= -80000000L) & (value < 100000000L), 20) END;
		shift := 0; initialized := FALSE;
		WHILE shift < width DO
			part := SHORT(value MOD 65536);
			IF part # 0 THEN
				IF initialized THEN Emit(c, L.MoveWide(width, L.movk, rd, part, shift))
				ELSE Emit(c, L.MoveWide(width, L.movz, rd, part, shift)); initialized := TRUE
				END
			END;
			value := value DIV 65536; INC(shift, 16)
		END;
		IF ~initialized THEN Emit(c, L.MoveWide(width, L.movz, rd, 0, 0)) END
	END LoadConstant;

	PROCEDURE Move* (c: Code; width, rd, rn: INTEGER);
	BEGIN
		Gpr(rd); Gpr(rn);
		IF rd # rn THEN Emit(c, L.LogicalReg(width, L.orr, FALSE, rd, L.zr, rn, L.lsl, 0)) END
	END Move;

	PROCEDURE Compare* (c: Code; width, a, b: INTEGER);
	BEGIN
		Gpr(a); Gpr(b);
		Emit(c, L.AddSubReg(width, TRUE, TRUE, L.zr, a, b, L.lsl, 0))
	END Compare;

	PROCEDURE TrapUnless* (c: Code; condition, number: INTEGER);
		VAR ok: INTEGER;
	BEGIN
		ok := NewLabel(c); JumpCond(c, condition, ok); Emit(c, L.Trap(number)); Bind(c, ok)
	END TrapUnless;

	PROCEDURE CheckedAddSub* (c: Code; width: INTEGER; sub: BOOLEAN; rd, a, b: INTEGER);
	BEGIN
		Gpr(rd); Gpr(a); Gpr(b);
		Emit(c, L.AddSubReg(width, sub, TRUE, rd, a, b, L.lsl, 0)); TrapUnless(c, L.vc, 138)
	END CheckedAddSub;

	PROCEDURE CheckedMul* (c: Code; width, rd, a, b, tmp, high: INTEGER);
	BEGIN
		Gpr(rd); Gpr(a); Gpr(b); Gpr(tmp); Gpr(high);
		ASSERT((tmp # rd) & (tmp # a) & (tmp # b) & (high # tmp) &
			(high # rd) & (high # a) & (high # b), 20);
		IF width = L.w64 THEN
			Emit(c, L.MulHigh(TRUE, high, a, b)); Emit(c, L.MulAdd(width, FALSE, rd, a, b, L.zr));
			Emit(c, L.ShiftImm(width, L.asr, tmp, rd, 63)); Compare(c, width, high, tmp)
		ELSE
			ASSERT(width = L.w32, 20);
			Emit(c, L.MulLong(TRUE, FALSE, tmp, a, b, L.zr));
			Emit(c, L.SignExtend(L.w64, 32, rd, tmp)); Compare(c, L.w64, tmp, rd)
		END;
		TrapUnless(c, L.eq, 138)
	END CheckedMul;

	PROCEDURE DivideFloor* (c: Code; width, q, r, a, b, tmp: INTEGER);
	(* a,b,q,r,tmp distinct; inputs remain live and intact. *)
		VAR nonzero, safe, done: INTEGER; min: LONGINT;
	BEGIN
		Gpr(a); Gpr(b); Gpr(q); Gpr(r); Gpr(tmp);
		ASSERT((a # b) & (q # r) & (q # a) & (q # b) &
			(r # a) & (r # b) & (tmp # a) & (tmp # b) & (tmp # q) & (tmp # r), 20);
		nonzero := NewLabel(c); JumpZero(c, width, b, nonzero, TRUE);
		Emit(c, L.Trap(139)); Bind(c, nonzero);
		safe := NewLabel(c); LoadConstant(c, width, tmp, -1); Compare(c, width, b, tmp);
		JumpCond(c, L.ne, safe);
		IF width = L.w32 THEN min := -80000000L ELSE min := MIN(LONGINT) END;
		LoadConstant(c, width, tmp, min); Compare(c, width, a, tmp);
		JumpCond(c, L.ne, safe); Emit(c, L.Trap(138)); Bind(c, safe);
		Emit(c, L.Divide(width, TRUE, q, a, b));
		Emit(c, L.MulAdd(width, TRUE, r, q, b, a));
		done := NewLabel(c); JumpZero(c, width, r, done, FALSE);
		Emit(c, L.LogicalReg(width, L.eor, FALSE, tmp, a, b, L.lsl, 0));
		Emit(c, L.AddSubImm(width, TRUE, TRUE, L.zr, tmp, 0, 0));
		JumpCond(c, L.pl, done);
		Emit(c, L.AddSubImm(width, TRUE, FALSE, q, q, 1, 0));
		Emit(c, L.AddSubReg(width, FALSE, FALSE, r, r, b, L.lsl, 0));
		Bind(c, done)
	END DivideFloor;

	PROCEDURE Memory* (c: Code; load, floating: BOOLEAN; bytes, rt, rn, displacement, scratch: INTEGER);
	BEGIN
		ASSERT((bytes = 1) OR (bytes = 2) OR (bytes = 4) OR (bytes = 8), 20);
		ASSERT((rn = L.sp) OR ((rn >= 0) & (rn < L.sp) & (rn # L.x18)), 20);
		IF (displacement >= 0) & (displacement MOD bytes = 0) & (displacement DIV bytes < 4096) THEN
			Emit(c, L.LoadStore(load, floating, bytes, rt, rn, displacement))
		ELSIF (displacement >= -256) & (displacement <= 255) THEN
			Emit(c, L.Unscaled(load, floating, bytes, rt, rn, displacement))
		ELSE
			Gpr(scratch); ASSERT((scratch # rn) & (floating OR load OR (scratch # rt)), 20);
			LoadConstant(c, L.w64, scratch, displacement);
			Emit(c, L.AddExtended(FALSE, FALSE, scratch, rn, scratch));
			Emit(c, L.LoadStore(load, floating, bytes, rt, scratch, 0))
		END
	END Memory;

	PROCEDURE Normalize (c: Code; bytes, rd, rn: INTEGER; signed: BOOLEAN);
	BEGIN
		IF bytes < 4 THEN
			IF signed THEN Emit(c, L.SignExtend(32, bytes * 8, rd, rn))
			ELSE Emit(c, L.ZeroExtend(32, bytes * 8, rd, rn))
			END
		ELSE Move(c, bytes * 8, rd, rn)
		END
	END Normalize;

	PROCEDURE LoadItem* (c: Code; IN x: L.Item; rd, scratch: INTEGER);
	(* Integer operands use the low W register for up to four bytes. *)
		VAR width: INTEGER;
	BEGIN
		IF x.floating THEN
			ASSERT((rd >= 0) & (rd <= 31), 20); width := x.bytes * 8;
			CASE x.mode OF
			| L.itemConst: LoadConstant(c, width, scratch, x.value); Emit(c, L.FloatBits(TRUE, width, rd, scratch))
			| L.itemRegister: IF rd # x.reg THEN Emit(c, L.FloatMove(width, rd, x.reg)) END
			| L.itemMemory: Memory(c, TRUE, TRUE, x.bytes, rd, x.reg, x.displacement, scratch)
			ELSE ASSERT(FALSE, 20)
			END
		ELSE
			Gpr(rd); width := MAX(32, x.bytes * 8);
			CASE x.mode OF
			| L.itemConst: LoadConstant(c, width, rd, x.value); Normalize(c, x.bytes, rd, rd, x.signed)
			| L.itemRegister: Gpr(x.reg); Normalize(c, x.bytes, rd, x.reg, x.signed)
			| L.itemMemory: Memory(c, TRUE, FALSE, x.bytes, rd, x.reg, x.displacement, scratch);
				IF x.signed & (x.bytes < 4) THEN Emit(c, L.SignExtend(32, x.bytes * 8, rd, rd)) END
			ELSE ASSERT(FALSE, 20)
			END
		END
	END LoadItem;

	PROCEDURE StoreItem* (c: Code; IN x: L.Item; source, scratch: INTEGER);
	(* Range checks are separate; a typed memory store writes exactly x.bytes. *)
	BEGIN
		IF ~x.floating THEN Gpr(source) END;
		IF x.mode = L.itemMemory THEN
			Memory(c, FALSE, x.floating, x.bytes, source, x.reg, x.displacement, scratch)
		ELSIF x.mode = L.itemRegister THEN
			IF x.floating THEN
				IF x.reg # source THEN Emit(c, L.FloatMove(x.bytes * 8, x.reg, source)) END
			ELSE Gpr(x.reg); Normalize(c, x.bytes, x.reg, source, x.signed)
			END
		ELSE ASSERT(FALSE, 20)
		END
	END StoreItem;

	PROCEDURE CheckNarrow* (c: Code; width, bits, source, scratch: INTEGER; signed: BOOLEAN);
	BEGIN
		Gpr(source); Gpr(scratch); ASSERT((scratch # source) & (bits < width), 20);
		IF signed THEN Emit(c, L.SignExtend(width, bits, scratch, source))
		ELSE Emit(c, L.ZeroExtend(width, bits, scratch, source))
		END;
		Compare(c, width, source, scratch); TrapUnless(c, L.eq, 134)
	END CheckNarrow;

	PROCEDURE CheckNotNil* (c: Code; reg, number: INTEGER);
		VAR ok: INTEGER;
	BEGIN
		Gpr(reg); ok := NewLabel(c); JumpZero(c, L.w64, reg, ok, TRUE);
		Emit(c, L.Trap(number)); Bind(c, ok)
	END CheckNotNil;

	PROCEDURE BoundsCheck* (c: Code; width, index, length: INTEGER);
	(* Length is nonnegative. The unsigned comparison also rejects negative indices. *)
	BEGIN Compare(c, width, index, length); TrapUnless(c, L.lo, 135)
	END BoundsCheck;

	PROCEDURE RecordTag* (c: Code; object, tag: INTEGER);
	BEGIN
		Gpr(object); Gpr(tag); CheckNotNil(c, object, 203);
		Emit(c, L.Unscaled(TRUE, FALSE, 8, tag, object, -8));
		Emit(c, L.ShiftImm(64, L.lsr, tag, tag, 2));
		Emit(c, L.ShiftImm(64, L.lsl, tag, tag, 2))
	END RecordTag;

	PROCEDURE TypeGuard* (c: Code; object, target, level, tag, tmp: INTEGER);
	(* Canonical Kernel.Type.base starts at byte 24. Preserve object and target. *)
	BEGIN
		Gpr(target); Gpr(tmp);
		ASSERT((level >= 0) & (level < 16) & (tag # object) & (tag # target) &
			(tmp # object) & (tmp # target) & (tmp # tag), 20);
		RecordTag(c, object, tag);
		Emit(c, L.LoadStore(TRUE, FALSE, 8, tmp, tag, 24 + 8 * level));
		Compare(c, 64, tmp, target); TrapUnless(c, L.eq, 132)
	END TypeGuard;

	PROCEDURE MethodAddress* (c: Code; tag, slot, destination, scratch: INTEGER);
	(* The FINALIZE slot is 0; method n is at descriptor -8*(n+1). *)
	BEGIN
		Gpr(tag); Gpr(destination); ASSERT((slot >= 0) & (slot < MAX(INTEGER) DIV 8), 20);
		Memory(c, TRUE, FALSE, 8, destination, tag, -8 * (slot + 1), scratch);
		CheckNotNil(c, destination, 202)
	END MethodAddress;

	PROCEDURE InitRegisters* (OUT r: Registers);
	BEGIN
		r.freeG := volatileGprs + savedGprs; r.freeF := volatileFprs + savedFprs;
		r.usedSavedG := {}; r.usedSavedF := {}
	END InitRegisters;

	PROCEDURE Take* (VAR r: Registers; floating, surviveCall: BOOLEAN): INTEGER;
		VAR pool: SET; i: INTEGER;
	BEGIN
		IF floating THEN
			IF surviveCall THEN pool := r.freeF * savedFprs ELSE pool := r.freeF * volatileFprs END
		ELSE
			IF surviveCall THEN pool := r.freeG * savedGprs ELSE pool := r.freeG * volatileGprs END
		END;
		FOR i := 0 TO 31 DO
			IF i IN pool THEN
				IF floating THEN EXCL(r.freeF, i); IF surviveCall THEN INCL(r.usedSavedF, i) END
				ELSE EXCL(r.freeG, i); IF surviveCall THEN INCL(r.usedSavedG, i) END
				END;
				RETURN i
			END
		END;
		RETURN -1 (* caller spills or reports register exhaustion *)
	END Take;

	PROCEDURE Release* (VAR r: Registers; floating: BOOLEAN; reg: INTEGER);
	BEGIN
		ASSERT((reg >= 0) & (reg <= 31), 20);
		IF floating THEN
			ASSERT((reg IN (volatileFprs + savedFprs)) & ~(reg IN r.freeF), 20); INCL(r.freeF, reg)
		ELSE
			ASSERT((reg IN (volatileGprs + savedGprs)) & ~(reg IN r.freeG), 20); INCL(r.freeG, reg)
		END
	END Release;

	PROCEDURE Saved* (IN r: Registers; OUT gprs, fprs: SET);
	BEGIN gprs := r.usedSavedG; fprs := r.usedSavedF
	END Saved;

	PROCEDURE Round (n, alignment: INTEGER): INTEGER;
	BEGIN ASSERT((n >= 0) & (n <= MAX(INTEGER) - alignment + 1), 20);
		RETURN (n + alignment - 1) DIV alignment * alignment
	END Round;

	PROCEDURE AdjustSP* (c: Code; allocate: BOOLEAN; bytes: INTEGER);
		VAR pages: INTEGER;
	BEGIN
		ASSERT((bytes >= 0) & (bytes MOD 16 = 0), 20);
		WHILE bytes >= 4096 DO
			IF allocate THEN
				(* Touch every page in order so that the stack guard is hit
				   instead of being skipped by a large frame. *)
				Emit(c, L.AddSubImm(L.w64, TRUE, FALSE, L.sp, L.sp, 1, 12));
				Emit(c, L.LoadStore(FALSE, FALSE, 8, L.zr, L.sp, 0));
				DEC(bytes, 4096)
			ELSE
				pages := MIN(4095, bytes DIV 4096);
				Emit(c, L.AddSubImm(L.w64, FALSE, FALSE, L.sp, L.sp, pages, 12));
				DEC(bytes, pages * 4096)
			END
		END;
		IF bytes # 0 THEN Emit(c, L.AddSubImm(L.w64, allocate, FALSE, L.sp, L.sp, bytes, 0)) END
	END AdjustSP;

	PROCEDURE SaveRegs (c: Code; IN f: Frame; load: BOOLEAN);
		VAR i, offset: INTEGER;
	BEGIN
		offset := f.localBytes;
		FOR i := L.x19 TO L.x28 DO
			IF i IN f.gprs THEN Memory(c, load, FALSE, 8, i, L.sp, offset, L.x16); INC(offset, 8) END
		END;
		FOR i := 8 TO 15 DO
			IF i IN f.fprs THEN Memory(c, load, TRUE, 8, i, L.sp, offset, L.x16); INC(offset, 8) END
		END
	END SaveRegs;

	PROCEDURE BeginFrame* (c: Code; localBytes: INTEGER; gprs, fprs: SET; OUT f: Frame);
		VAR i, n: INTEGER;
	BEGIN
		ASSERT((gprs - savedGprs = {}) & (fprs - savedFprs = {}), 20);
		ASSERT((localBytes >= 0) & (localBytes <= maxFrame), 20);
		f.localBytes := Round(localBytes, 8); n := f.localBytes;
		FOR i := 0 TO 31 DO
			IF i IN gprs THEN INC(n, 8) END;
			IF i IN fprs THEN INC(n, 8) END
		END;
		f.size := Round(n, 16); ASSERT(f.size <= maxFrame, 20);
		f.gprs := gprs; f.fprs := fprs; f.valid := TRUE;
		Emit(c, L.Pair(FALSE, FALSE, 8, L.fp, L.lr, L.sp, -16, L.preIndex));
		Emit(c, L.AddSubImm(L.w64, FALSE, FALSE, L.fp, L.sp, 0, 0));
		AdjustSP(c, TRUE, f.size); SaveRegs(c, f, FALSE)
	END BeginFrame;

	PROCEDURE EndFrame* (c: Code; IN f: Frame);
	BEGIN
		ASSERT(f.valid, 20); SaveRegs(c, f, TRUE); AdjustSP(c, FALSE, f.size);
		Emit(c, L.Pair(TRUE, FALSE, 8, L.fp, L.lr, L.sp, 16, L.postIndex));
		Emit(c, L.Return(L.lr))
	END EndFrame;

	PROCEDURE SpillRoot* (c: Code; IN f: Frame; reg, offset: INTEGER; reload: BOOLEAN);
	(* Explicit pointer spill slots: caller must keep SP at the frame base. *)
	BEGIN
		Gpr(reg); ASSERT(f.valid & (offset >= 0) & (offset MOD 8 = 0) &
			(offset <= f.localBytes - 8), 20);
		Emit(c, L.LoadStore(reload, FALSE, 8, reg, L.sp, offset))
	END SpillRoot;

	PROCEDURE Home (a: Allocator; id: INTEGER): INTEGER;
	BEGIN RETURN a.base + 8 * id
	END Home;

	PROCEDURE CheckValue (a: Allocator; id: INTEGER);
	BEGIN ASSERT((a # NIL) & ~a.finished & (id >= 0) & (id < LEN(a.values)) & a.values[id].used, 20)
	END CheckValue;

	PROCEDURE BeginAllocator* (c: Code; localBytes, maxValues: INTEGER; OUT a: Allocator);
	(* All virtual values have a reusable eight-byte home, addressed relative
	   to FP (stable even while reserving outgoing argument space). *)
		VAR i, locals: INTEGER;
	BEGIN
		ASSERT((localBytes >= 0) & (localBytes <= maxFrame) &
			(maxValues > 0) & (maxValues <= (maxFrame - Round(localBytes, 8)) DIV 8), 20);
		NEW(a); NEW(a.values, maxValues); a.code := c;
		locals := Round(localBytes, 8);
		BeginFrame(c, locals + maxValues * 8, {}, {}, a.frame);
		a.base := -a.frame.size + locals;
		FOR i := 0 TO maxValues - 1 DO
			a.values[i].reg := -1;
			Memory(c, FALSE, FALSE, 8, L.zr, L.fp, Home(a, i), L.x16)
		END
	END BeginAllocator;

	PROCEDURE LocalOffset* (a: Allocator; offset: INTEGER): INTEGER;
	BEGIN ASSERT((offset >= 0) & (offset < a.base + a.frame.size), 20);
		RETURN offset - a.frame.size
	END LocalOffset;

	PROCEDURE NewValue* (a: Allocator; bytes: INTEGER; floating, root: BOOLEAN): INTEGER;
		VAR i: INTEGER;
	BEGIN
		ASSERT(~a.finished & ((bytes = 1) OR (bytes = 2) OR (bytes = 4) OR (bytes = 8)), 20);
		ASSERT(~floating OR (bytes >= 4), 20); ASSERT(~root OR (~floating & (bytes = 8)), 20);
		i := 0;
		WHILE (i < LEN(a.values)) & a.values[i].used DO INC(i) END;
		ASSERT(i < LEN(a.values), 20);
		a.values[i].used := TRUE; a.values[i].defined := FALSE;
		a.values[i].floating := floating; a.values[i].root := root;
		a.values[i].bytes := bytes; a.values[i].reg := -1; a.values[i].pins := 0; a.values[i].owner := -1;
		RETURN i
	END NewValue;

	PROCEDURE Spill (a: Allocator; id: INTEGER);
		VAR v: Value;
	BEGIN
		v := a.values[id]; ASSERT(v.used & (v.pins = 0), 20);
		IF v.reg >= 0 THEN
			ASSERT(v.defined, 20);
			IF v.floating THEN Memory(a.code, FALSE, TRUE, v.bytes, v.reg, L.fp, Home(a, id), L.x16)
			ELSE Memory(a.code, FALSE, FALSE, 8, v.reg, L.fp, Home(a, id), L.x16)
			END;
			a.values[id].reg := -1
		END
	END Spill;

	PROCEDURE Ensure (a: Allocator; id: INTEGER; read: BOOLEAN): INTEGER;
		VAR pool: SET; i, r, victim: INTEGER; floating: BOOLEAN;
	BEGIN
		CheckValue(a, id); ASSERT(~read OR a.values[id].defined, 20);
		IF a.values[id].reg >= 0 THEN RETURN a.values[id].reg END;
		floating := a.values[id].floating;
		IF floating THEN pool := volatileFprs ELSE pool := volatileGprs END;
		victim := -1;
		FOR i := 0 TO LEN(a.values) - 1 DO
			IF a.values[i].used & (a.values[i].floating = floating) & (a.values[i].reg >= 0) THEN
				EXCL(pool, a.values[i].reg);
				IF (victim < 0) & (a.values[i].pins = 0) THEN victim := i END
			END
		END;
		IF pool = {} THEN
			ASSERT(victim >= 0, 20); r := a.values[victim].reg; Spill(a, victim)
		ELSE
			r := 0; WHILE ~(r IN pool) DO INC(r) END
		END;
		a.values[id].reg := r;
		IF read THEN
			IF floating THEN Memory(a.code, TRUE, TRUE, a.values[id].bytes, r, L.fp, Home(a, id), L.x16)
			ELSE Memory(a.code, TRUE, FALSE, 8, r, L.fp, Home(a, id), L.x16)
			END
		END;
		RETURN r
	END Ensure;

	PROCEDURE ReadValue* (a: Allocator; id: INTEGER): INTEGER;
		VAR r: INTEGER;
	BEGIN r := Ensure(a, id, TRUE); INC(a.values[id].pins); RETURN r
	END ReadValue;

	PROCEDURE WriteValue* (a: Allocator; id: INTEGER): INTEGER;
		VAR r: INTEGER;
	BEGIN
		CheckValue(a, id); ASSERT(a.values[id].pins = 0, 20);
		r := Ensure(a, id, FALSE); a.values[id].defined := TRUE;
		INC(a.values[id].pins); RETURN r
	END WriteValue;

	PROCEDURE Unpin* (a: Allocator; id: INTEGER);
	BEGIN CheckValue(a, id); ASSERT(a.values[id].pins > 0, 20); DEC(a.values[id].pins)
	END Unpin;

	PROCEDURE KeepOwner* (a: Allocator; id, owner: INTEGER);
	(* The strict original collector recognizes object starts, not interior
	   addresses. Transfer ownership of the exact pointer to the designator. *)
	BEGIN
		CheckValue(a,id); CheckValue(a,owner);
		ASSERT((id # owner) & (a.values[id].owner < 0) &
			a.values[owner].root & (a.values[owner].pins = 0),20);
		a.values[id].owner := owner
	END KeepOwner;

	PROCEDURE OwnerValue* (a: Allocator; id: INTEGER): INTEGER;
	BEGIN
		CheckValue(a,id); RETURN a.values[id].owner
	END OwnerValue;

	PROCEDURE FreeValue* (a: Allocator; id: INTEGER);
		VAR owner: INTEGER;
	BEGIN
		CheckValue(a, id); ASSERT(a.values[id].pins = 0, 20);
		IF a.values[id].root THEN Memory(a.code, FALSE, FALSE, 8, L.zr, L.fp, Home(a, id), L.x16) END;
		owner := a.values[id].owner;
		a.values[id].used := FALSE; a.values[id].reg := -1;
		IF owner >= 0 THEN FreeValue(a,owner) END
	END FreeValue;

	PROCEDURE FlushValues* (a: Allocator);
	(* Call before a safepoint/call or a control-flow edge. All defined live
	   values (including managed roots) are in conservative stack homes. *)
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO LEN(a.values) - 1 DO
			IF a.values[i].used THEN ASSERT(a.values[i].defined, 20); Spill(a, i) END
		END
	END FlushValues;

	PROCEDURE ValueHome* (a: Allocator; id: INTEGER): INTEGER;
	BEGIN CheckValue(a, id); ASSERT(a.values[id].defined & (a.values[id].reg < 0), 20); RETURN Home(a, id)
	END ValueHome;

	PROCEDURE RootHome* (a: Allocator; id: INTEGER): INTEGER;
	BEGIN CheckValue(a, id); ASSERT(a.values[id].root & a.values[id].defined, 20); RETURN Home(a, id)
	END RootHome;

	PROCEDURE FinishAllocator* (a: Allocator);
		VAR i: INTEGER;
	BEGIN
		ASSERT(~a.finished, 20);
		FOR i := 0 TO LEN(a.values) - 1 DO ASSERT(~a.values[i].used, 20) END;
		EndFrame(a.code, a.frame); a.finished := TRUE
	END FinishAllocator;

	PROCEDURE CheckedFloatToInt* (c: Code; fpWidth, intWidth, rd, source, rounded, bound, scratch: INTEGER; floor: BOOLEAN);
		VAR high, low: LONGINT;
	BEGIN
		ASSERT((fpWidth = 32) OR (fpWidth = 64), 20); ASSERT((intWidth = 32) OR (intWidth = 64), 20);
		ASSERT((rounded # bound) & (source # bound), 20); Gpr(rd); Gpr(scratch);
		IF fpWidth = 32 THEN
			IF intWidth = 32 THEN high := 4F000000L; low := 0CF000000L
			ELSE high := 5F000000L; low := 0DF000000L END
		ELSE
			IF intWidth = 32 THEN high := 41E0000000000000L; low := 0C1E0000000000000L
			ELSE high := 43E0000000000000L; low := 0C3E0000000000000L END
		END;
		Emit(c, L.FloatRound(fpWidth, floor, rounded, source));
		LoadConstant(c, fpWidth, scratch, low); Emit(c, L.FloatBits(TRUE, fpWidth, bound, scratch));
		Emit(c, L.FloatCompare(fpWidth, rounded, bound)); TrapUnless(c, L.ge, 134);
		LoadConstant(c, fpWidth, scratch, high); Emit(c, L.FloatBits(TRUE, fpWidth, bound, scratch));
		Emit(c, L.FloatCompare(fpWidth, rounded, bound)); TrapUnless(c, L.mi, 134);
		Emit(c, L.FloatConvert(FALSE, intWidth, fpWidth, rd, rounded))
	END CheckedFloatToInt;

	PROCEDURE CheckedFloatResize* (c: Code; rd, source, bound, scratch: INTEGER);
	(* Double -> single; reject NaN and values outside finite binary32. *)
	BEGIN
		ASSERT(source # bound, 20);
		LoadConstant(c,64,scratch,0C7EFFFFFE0000000L);
		Emit(c,L.FloatBits(TRUE,64,bound,scratch));
		Emit(c,L.FloatCompare(64,source,bound)); TrapUnless(c,L.ge,134);
		LoadConstant(c,64,scratch,47EFFFFFE0000000L);
		Emit(c,L.FloatBits(TRUE,64,bound,scratch));
		Emit(c,L.FloatCompare(64,source,bound)); TrapUnless(c,L.ls,134);
		Emit(c,L.FloatResize(FALSE,rd,source))
	END CheckedFloatResize;

	PROCEDURE InitArgs* (OUT a: ArgState; darwin: BOOLEAN);
	BEGIN a.gpr := 0; a.fpr := 0; a.stack := 0; a.darwin := darwin; a.unnamed := FALSE
	END InitArgs;

	PROCEDURE PlaceScalar* (VAR a: ArgState; floating: BOOLEAN; bytes: INTEGER; OUT loc: ArgLocation);
		VAR align, slot: INTEGER;
	BEGIN
		ASSERT((bytes = 1) OR (bytes = 2) OR (bytes = 4) OR (bytes = 8), 20);
		ASSERT(~floating OR (bytes = 4) OR (bytes = 8), 20);
		loc.bytes := bytes; loc.offset := -1; loc.reg := -1;
		ASSERT(~a.unnamed OR ((~floating & (bytes >= 4)) OR (floating & (bytes = 8))), 20);
		IF floating & (a.fpr < 8) & ~(a.darwin & a.unnamed) THEN loc.kind := argFpr; loc.reg := a.fpr; INC(a.fpr)
		ELSIF ~floating & (a.gpr < 8) & ~(a.darwin & a.unnamed) THEN loc.kind := argGpr; loc.reg := a.gpr; INC(a.gpr)
		ELSE
			IF a.darwin & ~a.unnamed THEN align := bytes; slot := bytes ELSE align := 8; slot := 8 END;
			loc.kind := argStack; loc.offset := Round(a.stack, align);
			ASSERT(loc.offset <= MAX(INTEGER) - slot, 20); a.stack := loc.offset + slot
		END
	END PlaceScalar;

	PROCEDURE BeginVariadic* (VAR a: ArgState);
	(* Named arguments are already placed. C default promotions are required
	   for unnamed arguments (float->double, smaller integers->int). *)
	BEGIN
		ASSERT(~a.unnamed, 20); a.unnamed := TRUE;
		IF a.darwin THEN a.stack := Round(a.stack, 8); a.gpr := 8; a.fpr := 8 END
	END BeginVariadic;

	PROCEDURE PlaceAggregate* (VAR a: ArgState; bytes, align, hfaCount, hfaBytes: INTEGER; OUT agg: AggregateLocation);
		VAR regs, slot, stackAlign: INTEGER;
	BEGIN
		ASSERT((bytes > 0) & ((align = 1) OR (align = 2) OR (align = 4) OR (align = 8) OR (align = 16)), 20);
		ASSERT((hfaCount = 0) OR ((hfaCount >= 1) & (hfaCount <= 4) &
			((hfaBytes = 4) OR (hfaBytes = 8)) & (bytes = hfaCount * hfaBytes)), 20);
		agg.bytes := bytes; agg.hfaCount := hfaCount; agg.hfaBytes := hfaBytes;
		agg.indirect := (hfaCount = 0) & (bytes > 16);
		IF agg.indirect THEN PlaceScalar(a, FALSE, 8, agg.location); RETURN END;
		agg.location.bytes := bytes; agg.location.reg := -1; agg.location.offset := -1;
		IF hfaCount > 0 THEN
			IF a.fpr + hfaCount <= 8 THEN
				agg.location.kind := argFpr; agg.location.reg := a.fpr; INC(a.fpr, hfaCount); RETURN
			END;
			a.fpr := 8
		ELSE
			regs := (bytes + 7) DIV 8;
			IF ~a.darwin & (align = 16) THEN a.gpr := Round(a.gpr, 2) END;
			IF a.gpr + regs <= 8 THEN
				agg.location.kind := argGpr; agg.location.reg := a.gpr; INC(a.gpr, regs); RETURN
			END;
			a.gpr := 8
		END;
		IF a.darwin & ~a.unnamed & (hfaCount > 0) THEN stackAlign := align; slot := bytes
		ELSE stackAlign := MAX(8, align); slot := Round(bytes, 8)
		END;
		agg.location.kind := argStack; agg.location.offset := Round(a.stack, stackAlign);
		ASSERT(agg.location.offset <= MAX(INTEGER) - slot, 20); a.stack := agg.location.offset + slot
	END PlaceAggregate;

	PROCEDURE AggregateResult* (bytes, hfaCount, hfaBytes: INTEGER; OUT agg: AggregateLocation);
		VAR a: ArgState;
	BEGIN
		InitArgs(a, TRUE); PlaceAggregate(a, bytes, 8, hfaCount, hfaBytes, agg);
		IF agg.indirect THEN agg.location.kind := argGpr; agg.location.reg := 8 END
	END AggregateResult;

	PROCEDURE CopyAggregate* (c: Code; source, destination, bytes, tmp: INTEGER);
	(* Nonoverlapping source and destination. x16 is reserved address scratch.
	   Exact byte count, including an odd-size final chunk, no overread. *)
		VAR i, n: INTEGER;
	BEGIN
		Gpr(source); Gpr(destination); Gpr(tmp);
		ASSERT((bytes >= 0) & (source # destination) & (tmp # source) &
			(tmp # destination) & (tmp # 16) & (source # 16) & (destination # 16), 20);
		i := 0;
		WHILE i < bytes DO
			n := 8; WHILE n > bytes - i DO n := n DIV 2 END;
			Memory(c, TRUE, FALSE, n, tmp, source, i, 16);
			Memory(c, FALSE, FALSE, n, tmp, destination, i, 16); INC(i, n)
		END
	END CopyAggregate;

	PROCEDURE ^ PassScalar* (c: Code; IN loc: ArgLocation; floating, signed: BOOLEAN; source, scratch: INTEGER);

	PROCEDURE PassAggregate* (c: Code; IN agg: AggregateLocation; source, copy, tmp: INTEGER);
	(* Caller chooses a nonoverlapping, correctly aligned copy for large
	   aggregates and reserves the classified outgoing stack area. *)
		VAR i, n, r, shift, chunk: INTEGER;
	BEGIN
		Gpr(source); Gpr(tmp); ASSERT((source >= 9) & (tmp >= 9) &
			(source # tmp) & (source # 16) & (tmp # 16), 20);
		IF agg.indirect THEN
			CopyAggregate(c, source, copy, agg.bytes, tmp);
			PassScalar(c, agg.location, FALSE, FALSE, copy, 16)
		ELSIF agg.location.kind = argFpr THEN
			FOR i := 0 TO agg.hfaCount - 1 DO
				Memory(c, TRUE, TRUE, agg.hfaBytes, agg.location.reg + i, source, i * agg.hfaBytes, 16)
			END
		ELSIF agg.location.kind = argStack THEN
			i := 0;
			WHILE i < agg.bytes DO
				n := 8; WHILE n > agg.bytes - i DO n := n DIV 2 END;
				Memory(c, TRUE, FALSE, n, tmp, source, i, 16);
				Memory(c, FALSE, FALSE, n, tmp, L.sp, agg.location.offset + i, 16); INC(i, n)
			END
		ELSE
			i := 0; r := agg.location.reg;
			WHILE i < agg.bytes DO
				n := MIN(8, agg.bytes - i);
				IF n = 8 THEN Memory(c, TRUE, FALSE, 8, r, source, i, 16); INC(i, 8)
				ELSE
					LoadConstant(c, 64, r, 0); shift := 0;
					WHILE n > 0 DO
						chunk := 4; WHILE chunk > n DO chunk := chunk DIV 2 END;
						Memory(c, TRUE, FALSE, chunk, tmp, source, i, 16);
						Emit(c, L.LogicalReg(64, L.orr, FALSE, r, r, tmp, L.lsl, shift));
						INC(i, chunk); DEC(n, chunk); INC(shift, chunk * 8)
					END
				END;
				INC(r)
			END
		END
	END PassAggregate;

	PROCEDURE PrepareAggregateResult* (c: Code; IN agg: AggregateLocation; buffer: INTEGER);
	BEGIN
		ASSERT(agg.indirect & (agg.location.reg = 8),20);
		Move(c,64,8,buffer)
	END PrepareAggregateResult;

	PROCEDURE ReceiveAggregate* (c: Code; IN agg: AggregateLocation; destination,tmp: INTEGER);
	(* Store direct result registers into the caller's result object. An
	   indirect result has already been written through x8. *)
		VAR i,n,r,chunk: INTEGER;
	BEGIN
		Gpr(destination); Gpr(tmp);
		ASSERT((destination >= 9) & (tmp >= 9) & (destination # tmp) &
			(destination # 16) & (tmp # 16),20);
		IF agg.indirect THEN RETURN END;
		IF agg.location.kind = argFpr THEN
			FOR i := 0 TO agg.hfaCount-1 DO
				Memory(c,FALSE,TRUE,agg.hfaBytes,agg.location.reg+i,destination,i*agg.hfaBytes,16)
			END
		ELSE
			ASSERT(agg.location.kind=argGpr,20); i := 0; r := agg.location.reg;
			WHILE i < agg.bytes DO
				n := MIN(8,agg.bytes-i);
				IF n=8 THEN Memory(c,FALSE,FALSE,8,r,destination,i,16); INC(i,8)
				ELSE
					Move(c,64,tmp,r);
					WHILE n>0 DO
						chunk:=4; WHILE chunk>n DO chunk:=chunk DIV 2 END;
						Memory(c,FALSE,FALSE,chunk,tmp,destination,i,16);
						INC(i,chunk); DEC(n,chunk);
						IF n>0 THEN Emit(c,L.ShiftImm(64,L.lsr,tmp,tmp,chunk*8)) END
					END
				END;
				INC(r)
			END
		END
	END ReceiveAggregate;

	PROCEDURE ReturnAggregate* (c: Code; IN agg: AggregateLocation; source,savedBuffer,tmp: INTEGER);
	(* Callee saves the incoming x8 buffer before any nested call. *)
	BEGIN
		IF agg.indirect THEN CopyAggregate(c,source,savedBuffer,agg.bytes,tmp)
		ELSE PassAggregate(c,agg,source,savedBuffer,tmp)
		END
	END ReturnAggregate;

	PROCEDURE DarwinVaStart* (c: Code; IN named: ArgState; cursor,scratch: INTEGER);
	BEGIN
		Gpr(cursor); Gpr(scratch); ASSERT(named.darwin & ~named.unnamed & (cursor # scratch),20);
		LoadConstant(c,64,scratch,LONG(Round(named.stack,8))+16);
		Emit(c,L.AddExtended(FALSE,FALSE,cursor,L.fp,scratch))
	END DarwinVaStart;

	PROCEDURE DarwinVaScalar* (c: Code; cursor, destination, bytes: INTEGER; floating: BOOLEAN);
	BEGIN
		Gpr(cursor); ASSERT((bytes=4) OR (bytes=8),20); ASSERT(~floating OR (bytes=8),20);
		ASSERT(floating OR (cursor # destination),20);
		Emit(c,L.LoadStore(TRUE,floating,bytes,destination,cursor,0));
		Emit(c,L.AddSubImm(64,FALSE,FALSE,cursor,cursor,8,0))
	END DarwinVaScalar;

	PROCEDURE DarwinVaAggregate* (c: Code; cursor,destination,bytes,align,hfaCount,scratch: INTEGER);
	(* Return an address of the argument, valid until the caller's frame
	   is unwound. An indirect argument is represented by a pointer. *)
		VAR slot, shift: INTEGER; indirect: BOOLEAN;
	BEGIN
		Gpr(cursor); Gpr(destination); Gpr(scratch);
		ASSERT((cursor # destination) & (cursor # scratch) & (destination # scratch) &
			(hfaCount>=0) & (hfaCount<=4) & (bytes>0) & ((align=1) OR (align=2) OR (align=4) OR (align=8) OR (align=16)),20);
		indirect := (hfaCount=0) & (bytes>16);
		IF indirect THEN slot:=8; shift:=3 ELSE slot:=Round(bytes,8);
			IF align=16 THEN shift:=4 ELSE shift:=3 END
		END;
		Emit(c,L.AddSubImm(64,FALSE,FALSE,cursor,cursor,ASH(1,shift)-1,0));
		Emit(c,L.ShiftImm(64,L.lsr,cursor,cursor,shift));
		Emit(c,L.ShiftImm(64,L.lsl,cursor,cursor,shift));
		IF indirect THEN Emit(c,L.LoadStore(TRUE,FALSE,8,destination,cursor,0))
		ELSE Move(c,64,destination,cursor)
		END;
		LoadConstant(c,64,scratch,slot); Emit(c,L.AddSubReg(64,FALSE,FALSE,cursor,cursor,scratch,L.lsl,0))
	END DarwinVaAggregate;

	PROCEDURE StackArgBytes* (IN a: ArgState): INTEGER;
	BEGIN RETURN Round(a.stack, 16)
	END StackArgBytes;

	PROCEDURE PassScalar* (c: Code; IN loc: ArgLocation; floating, signed: BOOLEAN; source, scratch: INTEGER);
	(* Caller reserves outgoing stack area, plans non-destructive register
	   moves, and has already spilled values live across the call. *)
	BEGIN
		ASSERT((loc.bytes = 1) OR (loc.bytes = 2) OR (loc.bytes = 4) OR (loc.bytes = 8), 20);
		IF loc.kind = argStack THEN
			ASSERT(loc.offset >= 0, 20); IF ~floating THEN Gpr(source) END;
			Memory(c, FALSE, floating, loc.bytes, source, L.sp, loc.offset, scratch)
		ELSIF loc.kind = argFpr THEN
			ASSERT(floating & ((loc.bytes = 4) OR (loc.bytes = 8)) & (loc.reg >= 0) & (loc.reg < 8), 20);
			IF source # loc.reg THEN Emit(c, L.FloatMove(loc.bytes * 8, loc.reg, source)) END
		ELSE
			ASSERT((loc.kind = argGpr) & ~floating & (loc.reg >= 0) & (loc.reg < 8), 20);
			Gpr(source);
			IF loc.bytes < 4 THEN
				IF signed THEN Emit(c, L.SignExtend(32, loc.bytes * 8, loc.reg, source))
				ELSE Emit(c, L.ZeroExtend(32, loc.bytes * 8, loc.reg, source))
				END
			ELSE Move(c, loc.bytes * 8, loc.reg, source)
			END
		END
	END PassScalar;

	PROCEDURE CallReg* (c: Code; reg: INTEGER);
	BEGIN Gpr(reg); Emit(c, L.BranchReg(TRUE, reg))
	END CallReg;
END DevCPCarm64.
