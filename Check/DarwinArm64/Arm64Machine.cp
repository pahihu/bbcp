MODULE CheckArm64Machine;
	IMPORT L := DevCPLarm64, C := DevCPCarm64, StdLog;

	PROCEDURE W (word: L.Word);
	BEGIN StdLog.String("W "); StdLog.Int(word); StdLog.Ln
	END W;

	PROCEDURE Start (IN name: ARRAY OF CHAR);
	BEGIN StdLog.String("BEGIN "); StdLog.String(name); StdLog.Ln
	END Start;

	PROCEDURE Finish (c: C.Code);
		VAR i: INTEGER;
	BEGIN
		C.Resolve(c);
		FOR i := 0 TO C.Count(c) - 1 DO W(C.WordAt(c, i)) END;
		StdLog.String("END"); StdLog.Ln
	END Finish;

	PROCEDURE Encodings;
	BEGIN
		Start("encodings");
		W(L.MoveWide(64, L.movz, 3, 1234H, 32));
		W(L.MoveWide(32, L.movn, 2, 1, 16));
		W(L.MoveWide(64, L.movk, 4, 0ABCDH, 48));
		W(L.AddSubReg(64, FALSE, TRUE, 1, 2, 3, L.lsl, 2));
		W(L.AddSubReg(32, TRUE, TRUE, 4, 5, 6, L.asr, 7));
		W(L.AddExtended(FALSE, FALSE, 9, L.sp, 10));
		W(L.AddSubImm(64, TRUE, FALSE, L.sp, L.sp, 1, 12));
		W(L.AddSubImm(64, TRUE, TRUE, L.zr, 10, 0, 0));
		W(L.LogicalReg(64, L.eor, FALSE, 3, 4, 5, L.ror, 13));
		W(L.LogicalReg(32, L.and, TRUE, 2, 3, 4, L.lsl, 5));
		W(L.ShiftImm(64, L.lsl, 1, 2, 7));
		W(L.ShiftImm(32, L.lsr, 3, 4, 31));
		W(L.ShiftImm(64, L.asr, 5, 6, 63));
		W(L.SignExtend(64, 32, 2, 1));
		W(L.MulLong(TRUE, FALSE, 5, 1, 2, 3));
		W(L.MulLong(FALSE, FALSE, 5, 1, 2, 3));
		W(L.MulHigh(TRUE, 5, 1, 2));
		W(L.MulHigh(FALSE, 5, 1, 2));
		W(L.MulAdd(64, FALSE, 6, 2, 3, 4));
		W(L.MulAdd(32, TRUE, 6, 2, 3, 4));
		W(L.Divide(64, TRUE, 0, 1, 2));
		W(L.Divide(32, FALSE, 0, 1, 2));
		W(L.Select(64, 1, 2, 3, L.lt));
		W(L.LoadStore(TRUE, FALSE, 1, 2, 3, 4095));
		W(L.LoadStore(FALSE, FALSE, 2, 2, 3, 8190));
		W(L.LoadStore(TRUE, FALSE, 8, 3, 4, 32760));
		W(L.Unscaled(TRUE, FALSE, 8, 3, 4, -8));
		W(L.Unscaled(TRUE, TRUE, 8, 0, 1, 28));
		W(L.Unscaled(FALSE, TRUE, 4, 0, 1, -7));
		W(L.Pair(FALSE, FALSE, 8, L.fp, L.lr, L.sp, -16, L.preIndex));
		W(L.Pair(TRUE, FALSE, 8, L.fp, L.lr, L.sp, 16, L.postIndex));
		W(L.Pair(FALSE, TRUE, 8, 8, 9, L.sp, -16, L.preIndex));
		W(L.Pair(TRUE, TRUE, 8, 8, 9, L.sp, 16, L.postIndex));
		W(L.Branch(FALSE, 4)); W(L.Branch(TRUE, -4));
		W(L.CondBranch(L.eq, 8));
		W(L.CompareBranch(64, TRUE, 0, 12)); W(L.CompareBranch(32, FALSE, 1, -8));
		W(L.BranchReg(FALSE, 16)); W(L.BranchReg(TRUE, 17)); W(L.Return(L.lr));
		W(L.ByteAddress(9, 17)); W(L.PageAddress(9, 0));
		W(L.Literal(FALSE, 8, 9, 8)); W(L.Literal(TRUE, 8, 9, -4));
		W(L.FloatBinary(64, L.fadd, 0, 1, 2));
		W(L.FloatBinary(32, L.fsub, 0, 1, 2));
		W(L.FloatBinary(64, L.fmul, 0, 1, 2));
		W(L.FloatBinary(32, L.fdiv, 0, 1, 2));
		W(L.FloatCompare(64, 1, 2)); W(L.FloatMove(64, 0, 1));
		W(L.FloatConvert(TRUE, 64, 64, 0, 1)); W(L.FloatConvert(FALSE, 64, 64, 0, 1));
		W(L.FloatBits(FALSE, 64, 0, 1)); W(L.FloatBits(TRUE, 64, 1, 0));
		W(L.FloatBits(FALSE, 32, 0, 1)); W(L.FloatBits(TRUE, 32, 1, 0));
		W(L.ZeroExtend(32, 8, 3, 1)); W(L.ShiftReg(64, L.ror, 0, 1, 2));
		W(L.SignedLoad(64, 1, 0, 1, 15, FALSE)); W(L.SignedLoad(32, 2, 2, 3, -3, TRUE));
		W(L.SignedLoad(64, 4, 0, 1, 12, FALSE));
		W(L.FloatResize(TRUE, 0, 1)); W(L.FloatResize(FALSE, 0, 1));
		W(L.Trap(138)); W(L.Svc(0)); W(L.Nop());
		StdLog.String("END"); StdLog.Ln
	END Encodings;

	PROCEDURE CheckReg (c: C.Code; width, reg: INTEGER; value: LONGINT);
	BEGIN
		C.LoadConstant(c, width, 15, value); C.Compare(c, width, reg, 15);
		C.TrapUnless(c, L.eq, 77)
	END CheckReg;

	PROCEDURE CheckDiv (c: C.Code; width: INTEGER; a, b, q, r: LONGINT);
	BEGIN
		C.LoadConstant(c, width, 9, a); C.LoadConstant(c, width, 10, b);
		C.DivideFloor(c, width, 11, 12, 9, 10, 13);
		CheckReg(c, width, 11, q); CheckReg(c, width, 12, r)
	END CheckDiv;

	PROCEDURE Execute;
		VAR c: C.Code; f: C.Frame; loop, callee: INTEGER; item: L.Item;
	BEGIN
		Start("execute"); c := C.New(1024, 128, 128, 4);
		C.BeginFrame(c, 8192, {19}, {8}, f); ASSERT(f.size = 8208);
		C.LoadConstant(c, 64, 19, 123456789012345L);
		C.SpillRoot(c, f, 19, 0, FALSE); C.LoadConstant(c, 64, 19, 0);
		C.SpillRoot(c, f, 19, 0, TRUE); CheckReg(c, 64, 19, 123456789012345L);
		C.Memory(c, FALSE, FALSE, 8, 19, L.sp, 4097, 14);
		C.Memory(c, TRUE, FALSE, 8, 9, L.sp, 4097, 14); CheckReg(c, 64, 9, 123456789012345L);
		L.Constant(-7, 1, FALSE, TRUE, item); C.LoadItem(c, item, 9, 14);
		L.MemoryItem(L.sp, 20, 1, FALSE, TRUE, item); C.StoreItem(c, item, 9, 14);
		C.LoadItem(c, item, 10, 14); CheckReg(c, 32, 10, -7);
		C.CheckNarrow(c, 32, 8, 10, 14, TRUE);
		L.Constant(4008000000000000L, 8, TRUE, FALSE, item); C.LoadItem(c, item, 16, 14);
		C.Emit(c, L.FloatConvert(FALSE, 64, 64, 9, 16)); CheckReg(c, 64, 9, 3);
		CheckDiv(c, 64, -17, 5, -4, 3); CheckDiv(c, 64, 17, -5, -4, -3);
		CheckDiv(c, 32, -17, -5, 3, -2); CheckDiv(c, 32, 17, 5, 3, 2);
		C.LoadConstant(c, 64, 9, -123456789); C.LoadConstant(c, 64, 10, 9);
		C.CheckedMul(c, 64, 9, 9, 10, 13, 14); CheckReg(c, 64, 9, -1111111101);
		C.LoadConstant(c, 32, 9, -17); C.LoadConstant(c, 32, 10, 5);
		C.CheckedMul(c, 32, 9, 9, 10, 13, 14); CheckReg(c, 32, 9, -85);
		C.LoadConstant(c, 64, 9, 3); loop := C.NewLabel(c); C.Bind(c, loop);
		C.Emit(c, L.AddSubImm(64, TRUE, TRUE, 9, 9, 1, 0)); C.JumpCond(c, L.ne, loop);
		C.LoadConstant(c, 64, 9, 3); C.Emit(c, L.FloatConvert(TRUE, 64, 64, 8, 9));
		C.Emit(c, L.FloatBinary(64, L.fadd, 8, 8, 8)); C.Emit(c, L.FloatConvert(FALSE, 64, 64, 0, 8));
		CheckReg(c, 64, 0, 6);
		callee := C.NewLabel(c); C.CallLabel(c, callee);
		CheckReg(c, 64, 0, 37); C.EndFrame(c, f);
		C.Bind(c, callee);
		C.LoadConstant(c, 64, 10, 31); C.CheckedAddSub(c, 64, FALSE, 0, 0, 10);
		C.Emit(c, L.Return(L.lr)); Finish(c)
	END Execute;

	PROCEDURE AbiCalls;
		VAR c: C.Code; f: C.Frame; a: C.ArgState; loc: C.ArgLocation;
			callee, i: INTEGER;
	BEGIN
		Start("abicalls"); c := C.New(256, 32, 32, 4);
		C.BeginFrame(c, 0, {}, {}, f);
		(* Harness supplies a genuine tag/type/receiver at x0,x1. *)
		C.TypeGuard(c, 0, 1, 1, 9, 10);
		C.RecordTag(c, 0, 9); C.MethodAddress(c, 9, 1, 10, 14);
		C.CallReg(c, 10); CheckReg(c, 64, 0, 37);
		C.InitArgs(a, TRUE);
		FOR i := 0 TO 7 DO
			C.PlaceScalar(a, FALSE, 8, loc); C.LoadConstant(c, 64, 9, i + 1);
			C.PassScalar(c, loc, FALSE, TRUE, 9, 14)
		END;
		C.AdjustSP(c, TRUE, 16);
		C.PlaceScalar(a, FALSE, 1, loc); C.LoadConstant(c, 32, 9, 9);
		C.PassScalar(c, loc, FALSE, FALSE, 9, 14);
		C.PlaceScalar(a, FALSE, 1, loc); C.LoadConstant(c, 32, 9, 10);
		C.PassScalar(c, loc, FALSE, FALSE, 9, 14);
		C.PlaceScalar(a, TRUE, 8, loc); C.LoadConstant(c, 64, 9, 3);
		C.Emit(c, L.FloatConvert(TRUE, 64, 64, 16, 9));
		C.PassScalar(c, loc, TRUE, FALSE, 16, 14);
		ASSERT(C.StackArgBytes(a) = 16);
		callee := C.NewLabel(c); C.CallLabel(c, callee);
		C.AdjustSP(c, FALSE, 16); CheckReg(c, 64, 0, 37);
		C.EndFrame(c, f);
		C.Bind(c, callee);
		CheckReg(c, 64, 0, 1); CheckReg(c, 64, 7, 8);
		C.Emit(c, L.LoadStore(TRUE, FALSE, 1, 9, L.sp, 0)); CheckReg(c, 32, 9, 9);
		C.Emit(c, L.LoadStore(TRUE, FALSE, 1, 9, L.sp, 1)); CheckReg(c, 32, 9, 10);
		C.Emit(c, L.FloatConvert(FALSE, 64, 64, 9, 0)); CheckReg(c, 64, 9, 3);
		C.LoadConstant(c, 64, 0, 37); C.Emit(c, L.Return(L.lr)); Finish(c)
	END AbiCalls;

	PROCEDURE Advanced;
		VAR c: C.Code; a: C.Allocator; ids: ARRAY 40 OF INTEGER;
			i,r,root,home,callee: INTEGER; item: L.Item;
	BEGIN
		Start("advanced"); c := C.New(4096,256,256,4);
		C.BeginAllocator(c,16,64,a);
		FOR i := 0 TO 19 DO
			ids[i] := C.NewValue(a,8,FALSE,FALSE); r := C.WriteValue(a,ids[i]);
			C.LoadConstant(c,64,r,i+100); C.Unpin(a,ids[i])
		END;
		FOR i := 20 TO 39 DO
			ids[i] := C.NewValue(a,8,TRUE,FALSE); r := C.WriteValue(a,ids[i]);
			C.LoadConstant(c,64,16,i); C.Emit(c,L.FloatConvert(TRUE,64,64,r,16));
			C.Unpin(a,ids[i])
		END;
		root := C.NewValue(a,8,FALSE,TRUE); r := C.WriteValue(a,root);
		C.LoadConstant(c,64,r,12345678L); C.Unpin(a,root); home := C.RootHome(a,root);
		C.FlushValues(a); C.AdjustSP(c,TRUE,16);
		C.Memory(c,TRUE,FALSE,8,9,L.fp,home,16); CheckReg(c,64,9,12345678L);
		callee := C.NewLabel(c); C.CallLabel(c,callee); C.AdjustSP(c,FALSE,16);
		FOR i := 0 TO 19 DO
			r := C.ReadValue(a,ids[i]); CheckReg(c,64,r,i+100);
			C.Unpin(a,ids[i]); C.FreeValue(a,ids[i])
		END;
		FOR i := 20 TO 39 DO
			r := C.ReadValue(a,ids[i]); C.Emit(c,L.FloatConvert(FALSE,64,64,9,r));
			CheckReg(c,64,9,i); C.Unpin(a,ids[i]); C.FreeValue(a,ids[i])
		END;
		r := C.ReadValue(a,root); CheckReg(c,64,r,12345678L);
		C.Unpin(a,root); C.FreeValue(a,root);
		C.Memory(c,TRUE,FALSE,8,9,L.fp,home,16); CheckReg(c,64,9,0);
		L.Constant(0BFF4000000000000L,8,TRUE,FALSE,item); C.LoadItem(c,item,16,16);
		C.CheckedFloatToInt(c,64,32,9,16,17,18,16,TRUE); CheckReg(c,32,9,-2);
		C.LoadConstant(c,64,16,0C3E0000000000000L); C.Emit(c,L.FloatBits(TRUE,64,16,16));
		C.CheckedFloatToInt(c,64,64,9,16,17,18,16,TRUE); CheckReg(c,64,9,MIN(LONGINT));
		C.LoadConstant(c,32,16,0BF800000L); C.Emit(c,L.FloatBits(TRUE,32,16,16));
		C.CheckedFloatToInt(c,32,32,9,16,17,18,16,TRUE); CheckReg(c,32,9,-1);
		C.LoadConstant(c,64,16,3FF0000000000000L); C.Emit(c,L.FloatBits(TRUE,64,16,16));
		C.CheckedFloatResize(c,17,16,18,16);
		C.Emit(c,L.FloatConvert(FALSE,32,32,9,17)); CheckReg(c,32,9,1);
		C.LoadConstant(c,64,0,37); C.FinishAllocator(a);
		C.Bind(c,callee);
		FOR i := 9 TO 15 DO C.LoadConstant(c,64,i,0) END;
		C.LoadConstant(c,64,16,0);
		FOR i := 16 TO 31 DO C.Emit(c,L.FloatBits(TRUE,64,i,16)) END;
		C.Emit(c,L.Return(L.lr)); Finish(c)
	END Advanced;

	PROCEDURE Aggregate;
		VAR c: C.Code; f,calleeFrame: C.Frame; a: C.ArgState; agg: C.AggregateLocation;
			loc: C.ArgLocation; callee,i: INTEGER;
	BEGIN
		Start("aggregate"); c := C.New(1024,128,128,4);
		C.BeginFrame(c,0,{19,20},{},f); C.Move(c,64,19,0); C.Move(c,64,20,1);
		C.InitArgs(a,TRUE); C.PlaceAggregate(a,12,4,0,0,agg);
		ASSERT((agg.location.kind=C.argGpr) & (agg.location.reg=0));
		C.PassAggregate(c,agg,19,20,9);
		C.PlaceAggregate(a,16,8,2,8,agg);
		ASSERT((agg.location.kind=C.argFpr) & (agg.location.reg=0));
		C.Emit(c,L.AddSubImm(64,FALSE,FALSE,10,19,16,0));
		C.PassAggregate(c,agg,10,20,9);
		C.PlaceAggregate(a,24,8,0,0,agg); ASSERT(agg.indirect & (agg.location.reg=2));
		C.Emit(c,L.AddSubImm(64,FALSE,FALSE,10,19,32,0));
		C.PassAggregate(c,agg,10,20,9);
		C.BeginVariadic(a); C.PlaceScalar(a,FALSE,4,loc); ASSERT(loc.offset=0);
		C.AdjustSP(c,TRUE,32); C.LoadConstant(c,32,9,41); C.PassScalar(c,loc,FALSE,TRUE,9,16);
		C.PlaceScalar(a,TRUE,8,loc); ASSERT(loc.offset=8);
		C.LoadConstant(c,64,9,5); C.Emit(c,L.FloatConvert(TRUE,64,64,16,9));
		C.PassScalar(c,loc,TRUE,FALSE,16,16);
		C.PlaceAggregate(a,12,4,0,0,agg); ASSERT(agg.location.offset=16);
		C.PassAggregate(c,agg,19,20,9); ASSERT(C.StackArgBytes(a)=32);
		callee := C.NewLabel(c);
		C.CallLabel(c,callee); C.AdjustSP(c,FALSE,32);
		C.AggregateResult(12,0,0,agg); C.ReceiveAggregate(c,agg,20,9);
		C.Memory(c,TRUE,FALSE,8,9,20,0,16); CheckReg(c,64,9,7);
		C.Memory(c,TRUE,FALSE,4,9,20,8,16); CheckReg(c,32,9,9);
		C.LoadConstant(c,64,0,37); C.EndFrame(c,f);
		C.Bind(c,callee); C.BeginFrame(c,0,{},{},calleeFrame);
		CheckReg(c,64,0,7); CheckReg(c,32,1,9);
		C.Emit(c,L.FloatConvert(FALSE,64,64,9,0)); CheckReg(c,64,9,3);
		C.Emit(c,L.FloatConvert(FALSE,64,64,9,1)); CheckReg(c,64,9,4);
		C.Memory(c,TRUE,FALSE,8,9,2,16,16); CheckReg(c,64,9,33);
		C.InitArgs(a,TRUE); C.PlaceAggregate(a,12,4,0,0,agg);
		C.PlaceAggregate(a,16,8,2,8,agg); C.PlaceAggregate(a,24,8,0,0,agg);
		C.DarwinVaStart(c,a,10,16); C.DarwinVaScalar(c,10,9,4,FALSE); CheckReg(c,32,9,41);
		C.DarwinVaScalar(c,10,16,8,TRUE);
		C.Emit(c,L.FloatConvert(FALSE,64,64,9,16)); CheckReg(c,64,9,5);
		C.DarwinVaAggregate(c,10,11,12,4,0,16);
		C.Memory(c,TRUE,FALSE,8,9,11,0,16); CheckReg(c,64,9,7);
		C.Memory(c,TRUE,FALSE,4,9,11,8,16); CheckReg(c,32,9,9);
		C.AggregateResult(12,0,0,agg); C.ReturnAggregate(c,agg,11,12,9);
		C.EndFrame(c,calleeFrame); Finish(c);
		C.InitArgs(a,TRUE);
		FOR i := 0 TO 7 DO C.PlaceScalar(a,FALSE,4,loc) END;
		C.PlaceScalar(a,FALSE,1,loc); ASSERT(loc.offset=0);
		C.PlaceAggregate(a,3,1,0,0,agg); ASSERT(agg.location.offset=8);
		C.PlaceScalar(a,FALSE,1,loc); ASSERT(loc.offset=16);
		C.AggregateResult(24,0,0,agg); ASSERT(agg.indirect & (agg.location.reg=8))
	END Aggregate;

	PROCEDURE Traps;
		VAR c: C.Code;
	BEGIN
		Start("overflow"); c := C.New(64, 16, 16, 4);
		C.LoadConstant(c, 64, 9, MAX(LONGINT)); C.LoadConstant(c, 64, 10, 1);
		C.CheckedAddSub(c, 64, FALSE, 0, 9, 10); C.Emit(c, L.Return(L.lr)); Finish(c);
		Start("divzero"); c := C.New(64, 16, 16, 4);
		C.LoadConstant(c, 64, 9, 7); C.LoadConstant(c, 64, 10, 0);
		C.DivideFloor(c, 64, 0, 12, 9, 10, 13); C.Emit(c, L.Return(L.lr)); Finish(c);
		Start("muloverflow"); c := C.New(64, 16, 16, 4);
		C.LoadConstant(c, 32, 9, 7FFFFFFFL); C.LoadConstant(c, 32, 10, 2);
		C.CheckedMul(c, 32, 0, 9, 10, 13, 14); C.Emit(c, L.Return(L.lr)); Finish(c);
		Start("divoverflow"); c := C.New(64, 16, 16, 4);
		C.LoadConstant(c, 64, 9, MIN(LONGINT)); C.LoadConstant(c, 64, 10, -1);
		C.DivideFloor(c, 64, 0, 12, 9, 10, 13); C.Emit(c, L.Return(L.lr)); Finish(c);
		Start("bounds"); c := C.New(16, 4, 4, 4);
		C.LoadConstant(c, 32, 9, -1); C.LoadConstant(c, 32, 10, 8);
		C.BoundsCheck(c, 32, 9, 10); C.Emit(c, L.Return(L.lr)); Finish(c);
		Start("narrow"); c := C.New(16, 4, 4, 4);
		C.LoadConstant(c, 32, 9, 128); C.CheckNarrow(c, 32, 8, 9, 14, TRUE);
		C.Emit(c, L.Return(L.lr)); Finish(c);
		Start("fpnan"); c := C.New(64,16,16,4);
		C.LoadConstant(c,64,16,7FF8000000000000L); C.Emit(c,L.FloatBits(TRUE,64,16,16));
		C.CheckedFloatToInt(c,64,64,9,16,17,18,16,TRUE);
		C.Emit(c,L.Return(L.lr)); Finish(c);
		Start("fpoverflow"); c := C.New(64,16,16,4);
		C.LoadConstant(c,64,16,43E0000000000000L); C.Emit(c,L.FloatBits(TRUE,64,16,16));
		C.CheckedFloatToInt(c,64,64,9,16,17,18,16,TRUE);
		C.Emit(c,L.Return(L.lr)); Finish(c);
		Start("fpresize"); c := C.New(64,16,16,4);
		C.LoadConstant(c,64,16,47F0000000000000L); C.Emit(c,L.FloatBits(TRUE,64,16,16));
		C.CheckedFloatResize(c,17,16,18,16);
		C.Emit(c,L.Return(L.lr)); Finish(c)
	END Traps;

	PROCEDURE Metadata;
		VAR c: C.Code; r: C.Relocation; pool: C.Registers; g, f: SET;
			a: C.ArgState; loc: C.ArgLocation; i, n: INTEGER;
	BEGIN
		c := C.New(8, 4, 4, 4); C.ExternalBranch(c, TRUE, 7, 0);
		C.ExternalAddress(c, 9, 8, 12); C.Resolve(c); ASSERT(C.RelocCount(c) = 3);
		C.GetReloc(c, 0, r); ASSERT((r.site = 0) & (r.kind = C.relCall26) & (r.symbol = 7));
		C.GetReloc(c, 1, r); ASSERT((r.site = 4) & (r.kind = C.relPage21) & (r.symbol = 8) & (r.addend = 12));
		C.GetReloc(c, 2, r); ASSERT((r.site = 8) & (r.kind = C.relLow12));
		C.InitRegisters(pool); FOR i := 9 TO 15 DO n := C.Take(pool, FALSE, FALSE); ASSERT(n = i) END;
		ASSERT(C.Take(pool, FALSE, FALSE) = -1);
		n := C.Take(pool, FALSE, TRUE); ASSERT(n = 19); C.Release(pool, FALSE, n);
		n := C.Take(pool, TRUE, TRUE); ASSERT(n = 8); C.Saved(pool, g, f); ASSERT((g = {19}) & (f = {8}));
		C.InitArgs(a, TRUE);
		FOR i := 0 TO 7 DO
			C.PlaceScalar(a, FALSE, 8, loc); ASSERT((loc.kind = C.argGpr) & (loc.reg = i));
			C.PlaceScalar(a, TRUE, 8, loc); ASSERT((loc.kind = C.argFpr) & (loc.reg = i))
		END;
		C.PlaceScalar(a, FALSE, 1, loc); ASSERT((loc.kind = C.argStack) & (loc.offset = 0));
		C.PlaceScalar(a, FALSE, 1, loc); ASSERT(loc.offset = 1);
		C.PlaceScalar(a, TRUE, 8, loc); ASSERT(loc.offset = 8); ASSERT(C.StackArgBytes(a) = 16);
		C.InitArgs(a, FALSE);
		FOR i := 0 TO 7 DO C.PlaceScalar(a, FALSE, 4, loc) END;
		C.PlaceScalar(a, FALSE, 1, loc); ASSERT(loc.offset = 0);
		C.PlaceScalar(a, FALSE, 1, loc); ASSERT(loc.offset = 8);
		ASSERT(C.StackArgBytes(a) = 16);
		ASSERT(L.Unsigned(L.Branch(FALSE, L.maxBranch)) = 15FFFFFFL);
		ASSERT(L.Unsigned(L.Branch(FALSE, L.minBranch)) = 16000000L);
		ASSERT(L.Unsigned(L.PageAddress(9, -1)) = 0F0FFFFE9L);
		StdLog.String("METADATA OK"); StdLog.Ln
	END Metadata;

	PROCEDURE Run*;
	BEGIN Encodings; Metadata; Execute; AbiCalls; Advanced; Aggregate; Traps; StdLog.String("ARM64 MACHINE OK"); StdLog.Ln
	END Run;

	PROCEDURE BadBranch*;
		VAR w: INTEGER;
	BEGIN w := L.Branch(FALSE, L.maxBranch + 4); W(w)
	END BadBranch;

	PROCEDURE BadOffset*;
		VAR w: INTEGER;
	BEGIN w := L.LoadStore(TRUE, FALSE, 8, 0, 1, 3); W(w)
	END BadOffset;
	PROCEDURE BadFixup*;
		VAR c: C.Code; label: INTEGER;
	BEGIN c := C.New(4, 4, 4, 4); label := C.NewLabel(c); C.Jump(c, label); C.Resolve(c)
	END BadFixup;
END CheckArm64Machine.
