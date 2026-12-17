MODULE DevCPVarm64;
(** First direct syntax-tree lowering. Uses the existing CP frontend and
    LP64 type model, DevCPCarm64's virtual register allocator, and raw
    AArch64 words and original-format OCF objects. No C generation. *)
	IMPORT T := DevCPT, DevCPM, DevCPB, DevCPP, DevCPLP64, E := DevCPEarm64, Kernel,
		L := DevCPLarm64, C := DevCPCarm64, Files, Documents, Stores,
		Utf, StdLog, StdTextConv, TextModels, TextViews, TextMappers;

	CONST
		var = 1; varPar = 2; con = 3; typ = 5; localProc = 6; exportedProc = 7; importedModule = 11; method = 13;
		ccall = -10; nilBit = 1;
		field = 4; arr = 2; openArr = 3; rec = 4; inPar = 3;
		nVar = 0; nVarPar = 1; nField = 2; nDeref = 3; nIndex = 4; nGuard = 5; nEguard = 6; nConst = 7; nType = 8; nProc = 9; nRange = 10; nMon = 11; nDy = 12; nCall = 13;
		nInitType = 14; nEnter = 18; nAssign = 19; nIf = 20; nCase = 21; nWhile = 22;
		nRepeat = 23; nLoop = 24; nExit = 25; nReturn = 26; nWith = 27; nTrap = 28; nComp = 30;
		times = 1; slash = 2; div = 3; mod = 4; and = 5; plus = 6; minus = 7; or = 8;
		eql = 9; neq = 10; lss = 11; leq = 12; gtr = 13; geq = 14; conv = 20; abs = 21; cap = 22; min = 34; max = 35; typOf = 36;
		member = 15; is = 16; ash = 17; msk = 18; len = 19; odd = 23; adr = 24; bit = 26; lsh = 27; rot = 28; val = 29; not = 33;
		getfn = 24; thisRecord = 45; thisArray = 46; putfn = 25; getrfn = 26; movefn = 31;
		processor* = 13;
        arithmeticChecks* = 1; assertions* = 2; objectOutput* = 3; oberonMode* = 30;
        (* Keep the established strict headless default; the original GUI
           compiler (AMD64 CPC.achk = 1) enables arithmetic checks only with +. *)
        defaultOptions* = {arithmeticChecks, assertions, objectOutput};
        editorOptions* = {assertions, objectOutput};
        (* Existing LP64 symbol-file/frontend dialect, not the OCF processor.
           The writer always emits processor 13. *)
        lp64Symbols = 12;
		maxArgs = 32; maxValues = 64; maxLocals = 1000000; maxRoots = 65536; maxObjectGlobals = 1000000H;
		union = 7; interface = 10;

	TYPE
		Proc = POINTER TO RECORD
			node: T.Node; next: Proc; localBytes, codeOffset: INTEGER
		END;
		CodeRef = POINTER TO RECORD
			obj: T.Object; site, offset: INTEGER; next: CodeRef
		END;
		DebugRef = POINTER TO RECORD
			site, pos, frameBase: INTEGER; name: T.String; scope: T.Object; next: DebugRef
		END;
		CaseBranch = POINTER TO RECORD
			node: T.Node; target: INTEGER; next: CaseBranch
		END;
		Arguments = ARRAY maxArgs OF RECORD id: INTEGER; loc: C.ArgLocation; floating,signed: BOOLEAN END;

	VAR code: C.Code; alloc: C.Allocator; procs: Proc;
		failed, objectMode, interfaceMode: BOOLEAN; locals, globals, returnLabel, level, closeOffset: INTEGER; refs: CodeRef;
		interfaceName: T.Name; debugFirst, debugLast: DebugRef;
        compileOptions: SET;
		rootCount, interfaceCount: INTEGER;
		rootOffsets, interfaceOffsets: ARRAY maxRoots OF INTEGER;

	PROCEDURE Error (IN text: ARRAY OF CHAR);
	BEGIN
		IF ~failed THEN StdLog.String("arm64 direct: "); StdLog.String(text); StdLog.Ln END;
		failed := TRUE
	END Error;

	PROCEDURE Scalar (t: T.Struct): BOOLEAN;
	BEGIN RETURN (t # NIL) & (t.form IN {T.Int32, T.Int64, T.Real32, T.Real64, T.Bool,T.Byte,T.Int8,T.Int16,T.Char8,T.Char16,T.Set, T.Pointer, T.NilTyp, T.ProcTyp}) &
		~((t.form = T.Pointer) & (t.sysflag = interface)) &
		((t.form # T.ProcTyp) OR (objectMode & (t.sysflag = 0)))
	END Scalar;

	PROCEDURE Floating (t: T.Struct): BOOLEAN;
	BEGIN RETURN t.form IN {T.Real32, T.Real64}
	END Floating;

	PROCEDURE Bytes (t: T.Struct): INTEGER;
	BEGIN
		IF t.form IN {T.Bool,T.Byte,T.Int8,T.Char8} THEN RETURN 1
		ELSIF t.form IN {T.Int16,T.Char16} THEN RETURN 2
		ELSIF t.form IN {T.Int32, T.Real32,T.Set} THEN RETURN 4
		ELSE RETURN 8
		END
	END Bytes;

	PROCEDURE Width (t: T.Struct): INTEGER;
	BEGIN RETURN MAX(32, Bytes(t)*8)
	END Width;

	PROCEDURE Signed(t: T.Struct): BOOLEAN;
	BEGIN RETURN t.form IN {T.Byte,T.Int8,T.Int16,T.Int32,T.Int64}
	END Signed;

	PROCEDURE Integral(t: T.Struct): BOOLEAN;
	BEGIN RETURN Signed(t) OR (t.form IN {T.Char8,T.Char16})
	END Integral;

	PROCEDURE Fit(t: T.Struct; width, r: INTEGER);
	BEGIN
		IF Integral(t) & (Bytes(t)*8 < width) THEN
			IF arithmeticChecks IN compileOptions THEN C.CheckNarrow(code,width,Bytes(t)*8,r,16,Signed(t)) END;
			IF Signed(t) THEN C.Emit(code,L.SignExtend(32,Bytes(t)*8,r,r))
			ELSE C.Emit(code,L.ZeroExtend(32,Bytes(t)*8,r,r))
			END
		END
	END Fit;

	PROCEDURE IntegerAddSub(w: INTEGER; sub: BOOLEAN; rd,a,b: INTEGER);
	BEGIN
		IF arithmeticChecks IN compileOptions THEN C.CheckedAddSub(code,w,sub,rd,a,b)
		ELSE C.Emit(code,L.AddSubReg(w,sub,FALSE,rd,a,b,L.lsl,0)) END
	END IntegerAddSub;

	PROCEDURE IntegerMul(w,rd,a,b: INTEGER);
	BEGIN
		IF arithmeticChecks IN compileOptions THEN C.CheckedMul(code,w,rd,a,b,16,17)
		ELSE C.Emit(code,L.MulAdd(w,FALSE,rd,a,b,L.zr)) END
	END IntegerMul;

	PROCEDURE ConvertInteger(src,dst: T.Struct; r: INTEGER);
	BEGIN
		IF Integral(src) & Integral(dst) THEN
			IF Width(src) < Width(dst) THEN
				IF Signed(src) THEN C.Emit(code,L.SignExtend(64,32,r,r))
				ELSE C.Move(code,32,r,r)
				END
			ELSIF (Bytes(dst) < Bytes(src)) OR (Signed(src) # Signed(dst)) THEN
				Fit(dst,Width(src),r)
			END
		END
	END ConvertInteger;

	PROCEDURE Make (t: T.Struct): INTEGER;
	BEGIN RETURN C.NewValue(alloc, Bytes(t), Floating(t), (t.form = T.Pointer) & ~t.untagged)
	END Make;

	PROCEDURE WidenFloat (id: INTEGER; src,dst: T.Struct): INTEGER;
	(* CheckAssign leaves nonconstant widening implicit. Convert the
	   virtual value before storing, passing or returning it so that the
	   register allocator also knows its new class and width. *)
		VAR result,r,rd: INTEGER;
	BEGIN
		IF Floating(dst) & (~Floating(src) OR (Width(src) # Width(dst))) THEN
			result := Make(dst); r := C.ReadValue(alloc,id); rd := C.WriteValue(alloc,result);
			IF Floating(src) THEN
				ASSERT((Width(src)=32) & (Width(dst)=64));
				C.Emit(code,L.FloatResize(TRUE,rd,r))
			ELSE
				ASSERT(Integral(src));
				C.Emit(code,L.FloatConvert(TRUE,Width(src),Width(dst),rd,r))
			END;
			C.Unpin(alloc,id); C.FreeValue(alloc,id); C.Unpin(alloc,result);
			RETURN result
		END;
		RETURN id
	END WidenFloat;

	PROCEDURE Constant (n: T.Node): LONGINT;
		VAR c: T.Const; hi, lo: INTEGER;
	BEGIN
		IF n.typ.form = T.NilTyp THEN RETURN 0 END;
		IF n.obj = NIL THEN c := n.conval ELSE c := n.obj.conval END;
		CASE n.typ.form OF
		| T.Set: RETURN LONG(ORD(c.setval)) MOD 100000000L
		| T.Int64:
			(* A widened small integer is already exact in intval. Do not
			   round-trip it through the floating-point split-word path. *)
			IF c.realval = 0 THEN RETURN c.intval END;
			E.GetLongWords(c, hi, lo); RETURN LONG(hi)*100000000L + LONG(lo) MOD 100000000L
		| T.Real64: E.GetRealWords(c, hi, lo); RETURN LONG(hi)*100000000L + LONG(lo) MOD 100000000L
		| T.Real32: E.GetRealWord(c, lo); RETURN LONG(lo) MOD 100000000L
		ELSE RETURN c.intval
		END
	END Constant;

	PROCEDURE Storage (t: T.Struct): BOOLEAN;
	BEGIN RETURN Scalar(t) OR ((t # NIL) & (t.comp IN {arr,rec}))
	END Storage;

	PROCEDURE Layout (t: T.Struct): INTEGER;
		VAR f: T.Object; ignored: INTEGER;
	BEGIN
		IF Scalar(t) THEN RETURN Bytes(t)
		ELSIF t.comp = arr THEN
			ignored := Layout(t.BaseTyp);
			IF ~failed THEN DevCPLP64.TypeSize(t) END
		ELSIF t.comp = rec THEN
			IF ~(t.sysflag IN {0,1,3,4,6,8}) THEN Error("unsupported record layout"); RETURN 0 END;
			IF (t.BaseTyp # NIL) & (t.BaseTyp.comp = rec) THEN ignored := Layout(t.BaseTyp) END;
			f := t.link;
			WHILE (f # NIL) & (f.mode = field) & ~failed DO
				IF (f.name^ # DevCPM.HdPtrName) & (f.name^ # DevCPM.HdUtPtrName) THEN
					ignored := Layout(f.typ)
				END;
				f := f.link
			END;
			IF ~failed THEN DevCPLP64.TypeSize(t) END
		ELSE Error("unsupported storage type"); RETURN 0
		END;
		RETURN t.size
	END Layout;

	PROCEDURE ByteArray(t: T.Struct): BOOLEAN;
	(* BYTE is Int8 in the current LP64 frontend dialect. *)
	BEGIN RETURN (t # NIL) & (t.comp = arr) & (t.BaseTyp.form IN {T.Byte,T.Int8})
	END ByteArray;

	PROCEDURE BitScalar(t: T.Struct): BOOLEAN;
	BEGIN RETURN Scalar(t) & (t.form IN {T.Byte,T.Int8,T.Int16,T.Int32,T.Int64,T.Real32,T.Real64,T.Set})
	END BitScalar;

	PROCEDURE LiteralAddress(obj: T.Object; offset, rd: INTEGER);
		VAR ref: CodeRef;
	BEGIN
		IF C.Position(code) MOD 8 # 0 THEN C.Emit(code,L.Nop()) END;
		C.Emit(code,L.Literal(FALSE,8,rd,8)); C.Emit(code,L.Branch(FALSE,12));
		NEW(ref); ref.obj := obj; ref.offset := offset; ref.site := C.Position(code);
		ref.next := refs; refs := ref;
		C.Emit(code,0); C.Emit(code,0)
	END LiteralAddress;

	PROCEDURE AddressValue (): INTEGER;
	BEGIN RETURN C.NewValue(alloc,8,FALSE,TRUE)
	END AddressValue;

	PROCEDURE ^ Statements (n: T.Node; exit: INTEGER);
	PROCEDURE ^ Expr (n: T.Node): INTEGER;
	PROCEDURE ^ Address (n: T.Node): INTEGER;
	PROCEDURE ^ FrameBase (target, r: INTEGER);
	PROCEDURE ^ RecordDescriptor(n: T.Node; address: INTEGER): INTEGER;
	PROCEDURE ^ CheckTag(id: INTEGER; target: T.Struct; equal: BOOLEAN);

	PROCEDURE RawView(t: T.Struct): BOOLEAN;
	(* Explicitly untagged, single dynamic dimension: the pointer is the data
	   address and carries no length or managed heap header. *)
	BEGIN RETURN (t # NIL) & (t.comp = openArr) & t.untagged & (t.n = 0) & Storage(t.BaseTyp)
	END RawView;

	PROCEDURE HeapView(t: T.Struct): BOOLEAN;
		VAR rank: INTEGER;
	BEGIN
		IF (t = NIL) OR (t.comp # openArr) THEN RETURN FALSE END;
		rank := t.n+1;
		IF (rank < 1) OR (rank > 16) THEN RETURN FALSE END;
		WHILE (t # NIL) & (t.comp = openArr) DO
			IF t.untagged OR (t.sysflag # 0) THEN RETURN FALSE END;
			t := t.BaseTyp
		END;
		RETURN Storage(t)
	END HeapView;

	PROCEDURE OpenView(t: T.Struct): BOOLEAN;
	BEGIN RETURN HeapView(t)
	END OpenView;

	PROCEDURE ArrayElement(t: T.Struct; rank: INTEGER): T.Struct;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO rank-1 DO
			IF (t = NIL) OR ~(t.comp IN {arr,openArr}) THEN RETURN NIL END;
			t := t.BaseTyp
		END;
		RETURN t
	END ArrayElement;

	PROCEDURE ArrayLengthAt (n: T.Node; address, dimension: INTEGER): INTEGER;
		VAR id,r,a,ra,owner,i: INTEGER; t: T.Struct; root: T.Node;
	BEGIN
		t := n.typ;
		FOR i := 0 TO dimension-1 DO
			IF (t = NIL) OR ~(t.comp IN {arr,openArr}) THEN Error("unsupported array dimension"); RETURN -1 END;
			t := t.BaseTyp
		END;
		IF (t = NIL) OR ((t.comp # arr) & ~HeapView(t)) THEN Error("unsupported array length"); RETURN -1 END;
		id := C.NewValue(alloc,4,FALSE,FALSE); r := C.WriteValue(alloc,id);
		IF t.comp = arr THEN C.LoadConstant(code,32,r,t.n)
		ELSE
			root := n;
			WHILE root.class = nIndex DO root := root.left END;
			IF (root.class IN {nVar,nVarPar}) & (root.obj # NIL) & (root.obj.mode IN {var,varPar}) &
				(root.obj.mnolev > 0) & OpenView(root.typ) THEN
				FrameBase(root.obj.mnolev,r);
				C.Memory(code,TRUE,FALSE,4,r,r,root.obj.adr+8+4*t.n,16)
			ELSIF objectMode & (root.class = nDeref) THEN
				C.LoadConstant(code,32,r,0); C.Unpin(alloc,id);
				a := address;
				IF a < 0 THEN a := Address(n); IF failed THEN RETURN -1 END END;
				owner := C.OwnerValue(alloc,a);
				IF owner < 0 THEN Error("missing heap array owner"); RETURN -1 END;
				ra := C.ReadValue(alloc,owner); r := C.WriteValue(alloc,id);
				(* Original Kernel length words: innermost dimension first. *)
				C.Memory(code,TRUE,FALSE,4,r,ra,24+4*t.n,16);
				C.Unpin(alloc,owner);
				IF address < 0 THEN C.FreeValue(alloc,a) END
			ELSE Error("unsupported open array view")
			END
		END;
		C.Unpin(alloc,id); RETURN id
	END ArrayLengthAt;

	PROCEDURE StringNode(n: T.Node): T.Node;
	BEGIN
		WHILE (n.class = nMon) & (n.subcl = conv) DO n := n.left END;
		IF (n.class = nDeref) & (n.subcl = 1) THEN n := n.left END;
		RETURN n
	END StringNode;

	PROCEDURE StringWidth(n: T.Node): INTEGER;
	BEGIN
		n := StringNode(n);
		IF n.typ.form = T.String8 THEN RETURN 1
		ELSIF n.typ.form = T.String16 THEN RETURN 2
		ELSIF (n.typ.comp = arr) OR OpenView(n.typ) OR RawView(n.typ) THEN
			IF n.typ.BaseTyp.form = T.Char8 THEN RETURN 1
			ELSIF n.typ.BaseTyp.form = T.Char16 THEN RETURN 2 END
		END;
		RETURN 0
	END StringWidth;

	PROCEDURE StringLiteral(n: T.Node; OUT id, length: INTEGER);
		VAR c: T.Const; wide: POINTER TO ARRAY OF CHAR;
			r,i,j,b,w,res,words: INTEGER; word,factor: LONGINT;
	BEGIN
		IF n.obj = NIL THEN c := n.conval ELSE c := n.obj.conval END;
		w := StringWidth(n);
		IF (c = NIL) OR (c.ext = NIL) OR (c.intval2 < 1) OR (c.intval2 > 65536) THEN
			Error("invalid string literal"); RETURN
		END;
		IF w = 2 THEN
			NEW(wide,c.intval2); Utf.Utf8ToString(c.ext^,wide^,res);
			IF res # 0 THEN Error("invalid wide string literal"); RETURN END
		END;
		(* ADR and B skip a word-padded read-only literal. No absolute
		   address or extra loader relocation is needed. *)
		words := (c.intval2*w+3) DIV 4;
		id := C.NewValue(alloc,8,FALSE,FALSE); r := C.WriteValue(alloc,id);
		C.Emit(code,L.ByteAddress(r,8)); C.Emit(code,L.Branch(FALSE,4+4*words));
		i := 0;
		WHILE i < words DO
			word := 0; factor := 1;
			FOR j := 0 TO 4 DIV w-1 DO
				b := 0;
				IF i*(4 DIV w)+j < c.intval2 THEN
					IF w = 1 THEN b := ORD(c.ext[i*4+j]) ELSE b := ORD(wide[i*2+j]) END
				END;
				word := word + factor*b;
				IF w = 1 THEN factor := factor*100H ELSE factor := factor*10000H END
			END;
			C.Emit(code,L.Bits(word)); INC(i)
		END;
		C.Unpin(alloc,id);
		length := C.NewValue(alloc,4,FALSE,FALSE); r := C.WriteValue(alloc,length);
		C.LoadConstant(code,32,r,c.intval2); C.Unpin(alloc,length)
	END StringLiteral;

	PROCEDURE StringView(n: T.Node; OUT id,length,w: INTEGER);
		VAR scan,r,rs,rl,loop,done,bound,rb: INTEGER; dollar: BOOLEAN;
	BEGIN
		(* The frontend can wrap a dollar view in a widening conversion.
		   The raw array still has no length header; scan its source width. *)
		WHILE (n.class = nMon) & (n.subcl = conv) DO n := n.left END;
		dollar := (n.class = nDeref) & (n.subcl = 1);
		n := StringNode(n); w := StringWidth(n);
		IF w = 0 THEN Error("unsupported string operand"); RETURN END;
		IF n.class = nConst THEN StringLiteral(n,id,length)
		ELSE
			id := Address(n); IF failed THEN RETURN END;
			IF dollar THEN
				bound := -1;
				IF ~RawView(n.typ) THEN bound := ArrayLengthAt(n,id,0); IF failed THEN RETURN END END;
				(* $ scans to NUL, bounded by the array capacity when one exists.
				   Raw untagged strings have no header; their caller owns validity. *)
				scan := C.NewValue(alloc,8,FALSE,FALSE); rs := C.WriteValue(alloc,scan);
				r := C.ReadValue(alloc,id); C.Move(code,64,rs,r); C.Unpin(alloc,id);
				length := C.NewValue(alloc,4,FALSE,FALSE); rl := C.WriteValue(alloc,length);
				C.LoadConstant(code,32,rl,0);
				loop := C.NewLabel(code); done := C.NewLabel(code); C.Bind(code,loop);
				IF bound >= 0 THEN
					rb := C.ReadValue(alloc,bound); C.Compare(code,32,rl,rb); C.TrapUnless(code,L.lo,202)
				END;
				C.Memory(code,TRUE,FALSE,w,17,rs,0,16);
				C.Emit(code,L.AddSubImm(32,FALSE,TRUE,rl,rl,1,0)); C.TrapUnless(code,L.vc,138);
				C.JumpZero(code,32,17,done,FALSE);
				C.Emit(code,L.AddSubImm(64,FALSE,FALSE,rs,rs,w,0)); C.Jump(code,loop);
				C.Bind(code,done); IF bound >= 0 THEN C.Unpin(alloc,bound); C.FreeValue(alloc,bound) END; C.Unpin(alloc,scan); C.FreeValue(alloc,scan); C.Unpin(alloc,length)
			ELSE length := ArrayLengthAt(n,id,0)
			END
		END
	END StringView;

	PROCEDURE ReleaseString(id,length: INTEGER);
	BEGIN
		C.Unpin(alloc,id); C.FreeValue(alloc,id);
		C.Unpin(alloc,length); C.FreeValue(alloc,length)
	END ReleaseString;

	PROCEDURE StringStep(address,count,width: INTEGER);
	BEGIN
		C.Emit(code,L.AddSubImm(64,FALSE,FALSE,address,address,width,0));
		C.Emit(code,L.AddSubImm(32,TRUE,FALSE,count,count,1,0))
	END StringStep;

	PROCEDURE CheckStringCount(r: INTEGER);
	BEGIN
		C.LoadConstant(code,32,16,0); C.Compare(code,32,r,16); C.TrapUnless(code,L.gt,202)
	END CheckStringCount;

	PROCEDURE AppendStrings(a,al,aw: INTEGER; right: T.Node);
	(* Copy a string or a chain of "+" operands to the destination address a
	   with capacity al (in characters). The two values are advanced in place and
	   stay unpinned; the caller releases them. As in the AMD64 backend the
	   frontend delivers right-nested plus nodes and has already introduced a
	   temporary when the destination overlaps an operand. Only the last operand
	   stores its terminator; capacity and source length are checked on every
	   character. *)
		VAR b,bl,bw,ra,rb,rl,rs,loop,done: INTEGER; op: T.Node; last: BOOLEAN;
	BEGIN
		REPEAT
			IF (right.class = nDy) & (right.subcl = plus) THEN op := right.left; right := right.right; last := FALSE
			ELSE op := right; last := TRUE
			END;
			StringView(op,b,bl,bw); IF failed THEN RETURN END;
			ra := C.ReadValue(alloc,a); rb := C.ReadValue(alloc,b);
			rl := C.ReadValue(alloc,al); rs := C.ReadValue(alloc,bl);
			loop := C.NewLabel(code); done := C.NewLabel(code); C.Bind(code,loop);
			CheckStringCount(rl); CheckStringCount(rs);
			C.Memory(code,TRUE,FALSE,bw,17,rb,0,16);
			IF aw < bw THEN
				C.LoadConstant(code,32,16,255); C.Compare(code,32,17,16); C.TrapUnless(code,L.ls,134)
			END;
			IF last THEN
				C.Memory(code,FALSE,FALSE,aw,17,ra,0,16);
				C.JumpZero(code,32,17,done,FALSE)
			ELSE
				C.JumpZero(code,32,17,done,FALSE);
				C.Memory(code,FALSE,FALSE,aw,17,ra,0,16)
			END;
			StringStep(ra,rl,aw); StringStep(rb,rs,bw); C.Jump(code,loop);
			C.Bind(code,done);
			ReleaseString(b,bl);
			C.Unpin(alloc,a); C.Unpin(alloc,al)
		UNTIL last
	END AppendStrings;

	PROCEDURE CopyString(n: T.Node);
		VAR a,al,aw: INTEGER;
	BEGIN
		StringView(n.left,a,al,aw); IF failed THEN RETURN END;
		AppendStrings(a,al,aw,n.right); IF failed THEN RETURN END;
		C.FreeValue(alloc,a); C.FreeValue(alloc,al)
	END CopyString;

	PROCEDURE ArrayLength(n: T.Node; dimension: INTEGER): INTEGER;
	BEGIN RETURN ArrayLengthAt(n,-1,dimension)
	END ArrayLength;

	PROCEDURE FrameBase (target, r: INTEGER);
		VAR i: INTEGER;
	BEGIN
		ASSERT((target > 0) & (target <= level));
		C.LoadConstant(code,64,16,C.LocalOffset(alloc,0));
		C.Emit(code,L.AddExtended(FALSE,FALSE,r,L.fp,16));
		FOR i := target+1 TO level DO C.Memory(code,TRUE,FALSE,8,r,r,0,16) END
	END FrameBase;

	PROCEDURE Address (n: T.Node): INTEGER;
		VAR id, r, base, index, i, offset, length, rl, stride, rs, dim: INTEGER; t: T.Struct;
	BEGIN
		IF failed THEN RETURN -1 END;
		IF (n = NIL) OR ~(Storage(n.typ) OR OpenView(n.typ) OR RawView(n.typ)) THEN Error("unsupported designator type"); RETURN -1 END;
		CASE n.class OF
		| nVar,nVarPar:
			IF (n.obj = NIL) OR ~(n.obj.mode IN {var,varPar}) OR
				((n.obj.mnolev < 0) & ~objectMode) OR (n.obj.mnolev > level) THEN Error("unsupported variable scope"); RETURN -1 END;
			id := AddressValue(); r := C.WriteValue(alloc,id);
			IF (n.obj.mnolev < 0) & (T.GlbMod[-n.obj.mnolev].library # NIL) THEN Error("unsupported foreign variable"); RETURN -1 END;
			IF objectMode & (n.obj.mnolev <= 0) THEN
				offset := 0; IF n.obj.mnolev = 0 THEN offset := n.obj.adr END;
				LiteralAddress(n.obj,offset,r);
				C.Unpin(alloc,id); RETURN id
			END;
			IF n.obj.mnolev = 0 THEN
				base := 28; offset := n.obj.adr
			ELSE FrameBase(n.obj.mnolev,r); base := r; offset := n.obj.adr
			END;
			C.LoadConstant(code,64,16,offset);
			C.Emit(code,L.AddExtended(FALSE,FALSE,r,base,16));
			IF (n.obj.mode = varPar) OR OpenView(n.typ) THEN C.Memory(code,TRUE,FALSE,8,r,r,0,16) END;
			C.Unpin(alloc,id); RETURN id
		| nField:
			id := Address(n.left); IF failed THEN RETURN -1 END;
			offset := Layout(n.left.typ); IF failed THEN RETURN -1 END;
			r := C.ReadValue(alloc,id); C.LoadConstant(code,64,16,n.obj.adr);
			C.Emit(code,L.AddExtended(FALSE,FALSE,r,r,16));
			C.Unpin(alloc,id); RETURN id
		| nDeref:
			IF (n.subcl # 0) OR ((n.typ.comp # rec) & ~(objectMode & ((n.typ.comp = arr) OR OpenView(n.typ) OR RawView(n.typ)))) THEN
				Error("unsupported dereference"); RETURN -1
			END;
			index := Expr(n.left); IF failed THEN RETURN -1 END;
			i := C.ReadValue(alloc,index); C.CheckNotNil(code,i,203);
			IF n.left.typ.untagged THEN id := C.NewValue(alloc,8,FALSE,FALSE)
			ELSE id := AddressValue()
			END;
			r := C.WriteValue(alloc,id); offset := 0;
			IF ~n.left.typ.untagged THEN
				IF n.typ.comp = arr THEN offset := 24 ELSIF OpenView(n.typ) THEN offset := 24+4*(n.typ.n+1) END
			END;
			C.Emit(code,L.AddSubImm(64,FALSE,FALSE,r,i,offset,0));
			C.Unpin(alloc,index); C.Unpin(alloc,id);
			IF n.left.typ.untagged THEN C.FreeValue(alloc,index)
			ELSE C.KeepOwner(alloc,id,index)
			END; RETURN id
		| nGuard,nEguard:
			IF ~objectMode OR (n.typ.comp # rec) THEN Error("unsupported record guard"); RETURN -1 END;
			id := Address(n.left); IF failed THEN RETURN -1 END;
			index := RecordDescriptor(n.left,id); IF failed THEN RETURN -1 END;
			CheckTag(index,n.typ,n.class = nEguard); RETURN id
		| nIndex:
			IF (n.left.typ.comp # arr) & ~OpenView(n.left.typ) & ~RawView(n.left.typ) THEN Error("unsupported array indexing"); RETURN -1 END;
			id := Address(n.left); index := Expr(n.right); IF failed THEN RETURN -1 END;
			IF RawView(n.left.typ) THEN
				r := C.ReadValue(alloc,id); i := C.ReadValue(alloc,index);
				IF Width(n.right.typ) = 32 THEN C.Emit(code,L.SignExtend(64,32,i,i)) END;
				C.LoadConstant(code,64,16,Layout(n.typ)); IF failed THEN RETURN -1 END;
				C.Emit(code,L.MulAdd(64,FALSE,r,i,16,r));
				C.Unpin(alloc,index); C.FreeValue(alloc,index); C.Unpin(alloc,id); RETURN id
			END;
			length := ArrayLengthAt(n.left,id,0); IF failed THEN RETURN -1 END;
			r := C.ReadValue(alloc,id); i := C.ReadValue(alloc,index);
			rl := C.ReadValue(alloc,length);
			C.BoundsCheck(code,Width(n.right.typ),i,rl);
			C.Unpin(alloc,length); C.FreeValue(alloc,length);
			IF HeapView(n.typ) THEN
				C.Unpin(alloc,id); C.Unpin(alloc,index);
				t := n.typ; WHILE t.comp = openArr DO t := t.BaseTyp END;
				offset := Layout(t); IF failed THEN RETURN -1 END;
				stride := C.NewValue(alloc,8,FALSE,FALSE); rs := C.WriteValue(alloc,stride);
				C.LoadConstant(code,64,rs,offset); C.Unpin(alloc,stride);
				FOR dim := 1 TO n.left.typ.n DO
					length := ArrayLengthAt(n.left,id,dim); IF failed THEN RETURN -1 END;
					rl := C.ReadValue(alloc,length); rs := C.ReadValue(alloc,stride);
					C.Emit(code,L.MulAdd(64,FALSE,rs,rs,rl,L.zr));
					C.Unpin(alloc,length); C.FreeValue(alloc,length); C.Unpin(alloc,stride)
				END;
				r := C.ReadValue(alloc,id); i := C.ReadValue(alloc,index); rs := C.ReadValue(alloc,stride);
				C.Emit(code,L.MulAdd(64,FALSE,r,i,rs,r));
				C.Unpin(alloc,stride); C.FreeValue(alloc,stride)
			ELSE
				C.LoadConstant(code,64,16,Layout(n.typ));
				C.Emit(code,L.MulAdd(64,FALSE,r,i,16,r))
			END;
			C.Unpin(alloc,index); C.FreeValue(alloc,index); C.Unpin(alloc,id); RETURN id
		ELSE Error("unsupported designator"); RETURN -1
		END
	END Address;

	PROCEDURE ReadDesignator (n: T.Node): INTEGER;
		VAR a, id, r, ra: INTEGER; item: L.Item;
	BEGIN
		a := Address(n); IF failed THEN RETURN -1 END;
		ra := C.ReadValue(alloc,a); id := Make(n.typ); r := C.WriteValue(alloc,id);
		L.MemoryItem(ra,0,Bytes(n.typ),Floating(n.typ),Signed(n.typ),item);
		C.LoadItem(code,item,r,16); C.Unpin(alloc,id);
		C.Unpin(alloc,a); C.FreeValue(alloc,a); RETURN id
	END ReadDesignator;

	PROCEDURE SnapshotOpen (source, length, stride: INTEGER): INTEGER;
	(* Standalone internal CP ABI: the caller owns a private stack copy.
	   The view is not a heap-array header and never reaches Kernel.NewArr. *)
		VAR dest,rs,rl,rd,count,rc,loop,done: INTEGER;
	BEGIN
		IF (stride <= 0) OR (stride > 30000) THEN Error("unsupported open array element size"); RETURN -1 END;
		rs := C.ReadValue(alloc,source); rl := C.ReadValue(alloc,length);
		(* The raw standalone ABI has a bounded temporary stack area. *)
		C.LoadConstant(code,32,16,30000 DIV stride);
		C.Compare(code,32,rl,16); C.TrapUnless(code,L.ls,135);
		count := C.NewValue(alloc,8,FALSE,FALSE); rc := C.WriteValue(alloc,count);
		C.LoadConstant(code,64,16,stride);
		C.Emit(code,L.MulAdd(64,FALSE,rc,rl,16,L.zr));
		C.Unpin(alloc,length);
		C.Emit(code,L.AddSubImm(64,FALSE,FALSE,16,rc,15,0));
		C.LoadConstant(code,64,17,-16);
		C.Emit(code,L.LogicalReg(64,L.and,FALSE,16,16,17,L.lsl,0));
		C.Emit(code,L.AddExtended(TRUE,FALSE,L.sp,L.sp,16));
		dest := AddressValue(); rd := C.WriteValue(alloc,dest);
		C.Emit(code,L.AddSubImm(64,FALSE,FALSE,rd,L.sp,0,0));
		C.Move(code,64,16,rd);
		loop := C.NewLabel(code); done := C.NewLabel(code);
		C.JumpZero(code,64,rc,done,FALSE); C.Bind(code,loop);
		C.Memory(code,TRUE,FALSE,1,17,rs,0,16);
		C.Emit(code,L.LoadStore(FALSE,FALSE,1,17,16,0));
		C.Emit(code,L.AddSubImm(64,FALSE,FALSE,rs,rs,1,0));
		C.Emit(code,L.AddSubImm(64,FALSE,FALSE,16,16,1,0));
		C.Emit(code,L.AddSubImm(64,TRUE,FALSE,rc,rc,1,0));
		C.JumpZero(code,64,rc,loop,TRUE); C.Bind(code,done);
		C.Unpin(alloc,count); C.FreeValue(alloc,count);
		C.Unpin(alloc,source); C.FreeValue(alloc,source);
		C.Unpin(alloc,dest); RETURN dest
	END SnapshotOpen;

	PROCEDURE RecordDescriptor(n: T.Node; address: INTEGER): INTEGER;
		VAR id,r,a: INTEGER;
	BEGIN
		IF ~objectMode OR (n.typ.comp # rec) OR n.typ.untagged THEN
			Error("unsupported record tag"); RETURN -1
		END;
		id := C.NewValue(alloc,8,FALSE,FALSE); r := C.WriteValue(alloc,id);
		WHILE n.class IN {nGuard,nEguard} DO n := n.left END;
		IF n.class = nDeref THEN
			a := C.ReadValue(alloc,address); C.RecordTag(code,a,r); C.Unpin(alloc,address)
		ELSIF (n.class IN {nVar,nVarPar}) & (n.obj # NIL) & (n.obj.mode = varPar) THEN
			FrameBase(n.obj.mnolev,r); C.Memory(code,TRUE,FALSE,8,r,r,n.obj.adr+8,16)
		ELSE LiteralAddress(E.TypeObj(n.typ),0,r)
		END;
		C.Unpin(alloc,id); RETURN id
	END RecordDescriptor;

	PROCEDURE RecordType(t: T.Struct): T.Struct;
	BEGIN
		IF t.form = T.Pointer THEN t := t.BaseTyp END;
		IF (t = NIL) OR (t.comp # rec) OR t.untagged THEN Error("unsupported tagged record type"); RETURN NIL END;
		RETURN t
	END RecordType;

	PROCEDURE CheckTag(id: INTEGER; target: T.Struct; equal: BOOLEAN);
		VAR r: INTEGER;
	BEGIN
		target := RecordType(target); IF failed THEN RETURN END;
		r := C.ReadValue(alloc,id);
		IF ~equal THEN C.Memory(code,TRUE,FALSE,8,r,r,24+8*target.extlev,16) END;
		LiteralAddress(E.TypeObj(target),0,16); C.Compare(code,64,r,16);
		IF equal THEN C.TrapUnless(code,L.eq,133) ELSE C.TrapUnless(code,L.eq,132) END;
		C.Unpin(alloc,id); C.FreeValue(alloc,id)
	END CheckTag;

	PROCEDURE PointerDescriptor(id: INTEGER; typ: T.Struct): INTEGER;
		VAR tag,r,a: INTEGER; t: T.Struct;
	BEGIN
		t := RecordType(typ); IF failed THEN RETURN -1 END;
		a := C.ReadValue(alloc,id); tag := C.NewValue(alloc,8,FALSE,FALSE); r := C.WriteValue(alloc,tag);
		C.RecordTag(code,a,r);
		C.Unpin(alloc,id); C.Unpin(alloc,tag); RETURN tag
	END PointerDescriptor;


	PROCEDURE RecordParameter(o: T.Object): BOOLEAN;
	BEGIN RETURN objectMode & (o.mode = varPar) & (o.typ.comp = rec) & ~o.typ.untagged
	END RecordParameter;

	(* SYSTEM.THISRECORD explicitly constructs the canonical address/tag
	   pair. It is not a record value, nor a new managed heap object. *)
	PROCEDURE ExplicitRecord(formal: T.Object; arg: T.Node): BOOLEAN;
	BEGIN
		RETURN RecordParameter(formal) & (arg.class = nDy) & (arg.subcl = thisRecord) &
			(arg.left.typ.form = T.Int64) & (arg.right.typ.form = T.Int64)
	END ExplicitRecord;

	(* SYSTEM.THISARRAY(adr, len) is an explicit address/length pair for a
	   one-dimensional tagged open-array VAR/OUT/IN formal. The caller
	   guarantees len elements at adr; no heap header is inferred. *)
	PROCEDURE ExplicitArray(formal: T.Object; arg: T.Node): BOOLEAN;
	BEGIN
		RETURN (formal.mode = varPar) & OpenView(formal.typ) & (formal.typ.n = 0) &
			(arg.class = nDy) & (arg.subcl = thisArray) &
			(arg.left.typ.form = T.Int64) & Integral(arg.right.typ)
	END ExplicitArray;

	PROCEDURE Foreign(o: T.Object): BOOLEAN;
	BEGIN RETURN (o # NIL) & (o.mnolev < 0) & (T.GlbMod[-o.mnolev].library # NIL)
	END Foreign;

	PROCEDURE ForeignScalar(t: T.Struct): BOOLEAN;
	BEGIN RETURN Scalar(t) & ~(t.form = T.ProcTyp) & ((t.form # T.Pointer) OR t.untagged)
	END ForeignScalar;

	(* A C const character array has only an address, no CP length.
	   Keep this subset read-only and exclude aggregate value arguments. *)
	PROCEDURE ForeignString(f: T.Object): BOOLEAN;
	BEGIN
		RETURN (f.mode = varPar) & (f.vis = inPar) & RawView(f.typ) &
			(f.typ.BaseTyp.form IN {T.Char8,T.Char16})
	END ForeignString;

	(* Only scalar, untagged record and fixed untagged scalar array (fd_set)
	   reference parameters use the C address-only ABI. Nullable references require the frontend's [nil]. *)
	PROCEDURE ForeignReference(f: T.Object): BOOLEAN;
	BEGIN
		RETURN (f.mode = varPar) & (f.sysflag IN {0,nilBit}) &
			(ForeignScalar(f.typ) OR ((f.typ.comp = rec) & f.typ.untagged) OR
			((f.typ.comp = arr) & f.typ.untagged & ForeignScalar(f.typ.BaseTyp)))
	END ForeignReference;

	PROCEDURE CStringPointer(f: T.Object; arg: T.Node): BOOLEAN;
	BEGIN
		RETURN (f.mode = var) & (f.typ.form = T.Pointer) & f.typ.untagged &
			RawView(f.typ.BaseTyp) & (f.typ.BaseTyp.BaseTyp.form IN {T.Char8,T.Char16}) &
			(StringWidth(arg) = Bytes(f.typ.BaseTyp.BaseTyp))
	END CStringPointer;

	(* The frontend permits ADR of an untagged record for a pointer to
	   that record. Retain the exact type check and never narrow the address. *)
	PROCEDURE RecordAddress(f: T.Object; arg: T.Node): BOOLEAN;
	BEGIN
		RETURN (f.mode = var) & (f.typ.form = T.Pointer) & f.typ.untagged &
			(f.typ.BaseTyp.comp = rec) & (arg.class = nMon) & (arg.subcl = adr) &
			(arg.left.typ = f.typ.BaseTyp)
	END RecordAddress;

	PROCEDURE ForeignArray(f: T.Object): BOOLEAN;
	BEGIN
		RETURN (f.mode = varPar) & (f.vis = inPar) & RawView(f.typ) &
			(ForeignScalar(f.typ.BaseTyp) OR ((f.typ.BaseTyp.comp = rec) & f.typ.BaseTyp.untagged))
	END ForeignArray;

	PROCEDURE ForeignSignature(p: T.Object): BOOLEAN;
		VAR f: T.Object;
	BEGIN
		IF (p.sysflag # ccall) OR ((p.typ.form # T.NoTyp) & ~ForeignScalar(p.typ)) THEN RETURN FALSE END;
		f := p.link;
		WHILE f # NIL DO
			IF ~((f.mode = var) & (f.sysflag = 0) & ForeignScalar(f.typ)) &
				~((f.sysflag = 0) & ForeignArray(f)) & ~ForeignReference(f) THEN RETURN FALSE END;
			f := f.link
		END;
		RETURN TRUE
	END ForeignSignature;

	(* Native C callbacks: module-level, no hidden arguments, at most
	   eight integer-register parameters. The CP and Apple AAPCS64
	   layouts coincide for these full-width scalars and raw references. *)
	PROCEDURE CallbackSignature(p: T.Object): BOOLEAN;
		VAR f: T.Object; n: INTEGER;
	BEGIN
		IF ~objectMode OR (p.sysflag # ccall) OR (p.mnolev # 0) OR
			~(p.mode IN {localProc,exportedProc}) OR
			~((p.typ.form IN {T.NoTyp,T.Int32,T.Int64}) OR
				((p.typ.form = T.Pointer) & p.typ.untagged)) THEN RETURN FALSE END;
		f:=p.link; n:=0;
		WHILE f#NIL DO
			IF (f.sysflag # 0) OR
				~((f.mode = var) & ((f.typ.form IN {T.Int32,T.Int64}) OR
					((f.typ.form = T.Pointer) & f.typ.untagged)) OR
				  (f.mode = varPar) & (f.typ.comp = rec) & f.typ.untagged) THEN RETURN FALSE END;
			INC(n); f:=f.link
		END;
		RETURN n<=8
	END CallbackSignature;

	(* A string constant passed by value to a fixed CHAR array has the
	   formal array's capacity, not the literal's storage extent. *)
	PROCEDURE FixedStringParameter(formal: T.Object; arg: T.Node): BOOLEAN;
	BEGIN
		RETURN ((formal.mode = var) OR (formal.mode = varPar) & (formal.vis = inPar)) & (formal.typ.comp = arr) &
			(formal.typ.BaseTyp.form IN {T.Char8,T.Char16}) &
			(StringNode(arg).class = nConst) & (StringWidth(arg) > 0)
	END FixedStringParameter;

	PROCEDURE FixedStringView(formal: T.Object; arg: T.Node): BOOLEAN;
		VAR n: T.Node;
	BEGIN
		n:=StringNode(arg);
		RETURN (formal.mode=varPar) & (formal.vis=inPar) &
			(formal.typ.comp=arr) & (n.typ.comp=arr) &
			(formal.typ.n=n.typ.n) & (formal.typ.BaseTyp=n.typ.BaseTyp) &
			(StringWidth(arg)>0)
	END FixedStringView;

	PROCEDURE FixedStringDynamic(formal: T.Object; arg: T.Node): BOOLEAN;
	(* A non-constant string (a $ view or a concatenation temporary) passed
	   to a fixed character-array value or IN formal. *)
	BEGIN
		RETURN ((formal.mode = var) OR (formal.mode = varPar) & (formal.vis = inPar)) & (formal.typ.comp = arr) &
			(formal.typ.BaseTyp.form IN {T.Char8,T.Char16}) &
			(StringNode(arg).class # nConst) & (StringWidth(arg) > 0) &
			(arg.class = nDeref) & (arg.subcl = 1)
	END FixedStringDynamic;

	PROCEDURE FixedStringDynamicCopy(arg: T.Node; t: T.Struct; VAR copies: INTEGER): INTEGER;
	(* Build a zero-filled argument block of the formal's size on the stack and
	   copy the string into it with the same checks as an assignment. The
	   callee copies the aggregate from this address. *)
		VAR dest,scan,cap,r,rc,size,bytes,i,w: INTEGER;
	BEGIN
		w := Bytes(t.BaseTyp); size := Layout(t); IF failed THEN RETURN -1 END;
		IF (size < w) OR (size > 30000) THEN Error("invalid fixed string parameter"); RETURN -1 END;
		bytes := (size+15) DIV 16*16;
		IF copies > 30000-bytes THEN Error("oversized aggregate argument area"); RETURN -1 END;
		C.AdjustSP(code,TRUE,bytes); INC(copies,bytes);
		dest := AddressValue(); r := C.WriteValue(alloc,dest);
		C.Emit(code,L.AddSubImm(64,FALSE,FALSE,r,L.sp,0,0));
		FOR i := 0 TO bytes-8 BY 8 DO C.Memory(code,FALSE,FALSE,8,L.zr,r,i,16) END;
		scan := C.NewValue(alloc,8,FALSE,FALSE); rc := C.WriteValue(alloc,scan);
		C.Move(code,64,rc,r); C.Unpin(alloc,scan); C.Unpin(alloc,dest);
		cap := C.NewValue(alloc,4,FALSE,FALSE); rc := C.WriteValue(alloc,cap);
		C.LoadConstant(code,32,rc,size DIV w); C.Unpin(alloc,cap);
		AppendStrings(scan,cap,w,arg); IF failed THEN RETURN -1 END;
		C.FreeValue(alloc,scan); C.FreeValue(alloc,cap);
		RETURN dest
	END FixedStringDynamicCopy;

	PROCEDURE FixedStringCopy(arg: T.Node; t: T.Struct; VAR copies: INTEGER): INTEGER;
		VAR n: T.Node; c: T.Const; source,length,dest,r,j,i,b,w,size,bytes: INTEGER;
	BEGIN
		n := StringNode(arg); IF n.obj = NIL THEN c := n.conval ELSE c := n.obj.conval END;
		w := Bytes(t.BaseTyp); b := StringWidth(n); size := Layout(t);
		IF failed THEN RETURN -1 END;
		IF (c = NIL) OR (c.intval2 < 1) OR (c.intval2 > size DIV w) OR (size > 30000) THEN
			Error("invalid fixed string parameter"); RETURN -1
		END;
		bytes := (size+15) DIV 16*16;
		IF copies > 30000-bytes THEN Error("oversized aggregate argument area"); RETURN -1 END;
		StringLiteral(n,source,length); IF failed THEN RETURN -1 END;
		C.FreeValue(alloc,length);
		C.AdjustSP(code,TRUE,bytes); INC(copies,bytes);
		dest := AddressValue(); r := C.WriteValue(alloc,dest);
		C.Emit(code,L.AddSubImm(64,FALSE,FALSE,r,L.sp,0,0));
		FOR i := 0 TO bytes-8 BY 8 DO C.Memory(code,FALSE,FALSE,8,L.zr,r,i,16) END;
		j := C.ReadValue(alloc,source);
		FOR i := 0 TO c.intval2-1 DO
			C.Memory(code,TRUE,FALSE,b,17,j,i*b,16);
			IF w < b THEN C.LoadConstant(code,32,16,255); C.Compare(code,32,17,16); C.TrapUnless(code,L.ls,134) END;
			C.Memory(code,FALSE,FALSE,w,17,r,i*w,16)
		END;
		C.Unpin(alloc,source); C.FreeValue(alloc,source); C.Unpin(alloc,dest);
		RETURN dest
	END FixedStringCopy;

	PROCEDURE Call (n: T.Node; discard: BOOLEAN): INTEGER;
		VAR p, formal: T.Object; arg: T.Node; a: C.ArgState; list: Arguments;
			i,j,id,r,bytes, copies, size, dest, length, savedSP, callee, tag, rank,k,count,rc,rl: INTEGER; rt,at: T.Struct; lens: ARRAY 16 OF INTEGER;
	BEGIN
		IF n.left = NIL THEN Error("missing call designator"); RETURN -1 END;
		p := NIL; callee := -1;
		IF n.left.class = nProc THEN
			p := n.left.obj;
			IF (p = NIL) OR (((p.mnolev < 0) & ~objectMode) OR (p.mnolev > level)) OR
				~((p.mode IN {localProc,exportedProc}) OR (objectMode & (p.mode = method))) OR
				((p.sysflag # 0) & ~(objectMode & Foreign(p) & ForeignSignature(p))) THEN
				Error("unsupported call"); RETURN -1
			END;
			IF Foreign(p) & ~ForeignSignature(p) THEN Error("unsupported foreign signature"); RETURN -1 END;
			formal := p.link
		ELSIF objectMode & (n.left.typ.form = T.ProcTyp) & (n.left.typ.sysflag = 0) THEN
			formal := n.left.typ.link; callee := Expr(n.left); IF failed THEN RETURN -1 END;
			r := C.ReadValue(alloc,callee); C.CheckNotNil(code,r,203); C.Unpin(alloc,callee)
		ELSE Error("unsupported call designator"); RETURN -1
		END;
		savedSP := C.NewValue(alloc,8,FALSE,FALSE); r := C.WriteValue(alloc,savedSP);
		C.Emit(code,L.AddSubImm(64,FALSE,FALSE,r,L.sp,0,0)); C.Unpin(alloc,savedSP);
		C.InitArgs(a,TRUE); i := 0; copies := 0; arg := n.right;
		IF (p # NIL) & (p.mode = method) & ((formal = NIL) OR (arg = NIL) OR (n.left.subcl > 2)) THEN
			Error("unsupported method receiver"); RETURN -1
		END;
		WHILE (arg # NIL) & ~failed DO
			IF (p # NIL) & Foreign(p) & (formal # NIL) & ForeignReference(formal) & (arg.typ.form = T.NilTyp) THEN
				IF (i >= maxArgs) OR ~ODD(formal.sysflag DIV nilBit) THEN
					Error("nonnullable foreign reference"); RETURN -1
				END;
				id := C.NewValue(alloc,8,FALSE,FALSE); r := C.WriteValue(alloc,id);
				C.LoadConstant(code,64,r,0); C.Unpin(alloc,id);
				list[i].id := id; list[i].floating := FALSE; list[i].signed := FALSE;
				C.PlaceScalar(a,FALSE,8,list[i].loc);
				INC(i); arg := arg.link; formal := formal.link
			ELSIF (formal # NIL) & RecordAddress(formal,arg) THEN
				IF i >= maxArgs THEN Error("too many foreign address arguments"); RETURN -1 END;
				id := Address(arg.left); IF failed THEN RETURN -1 END;
				list[i].id := id; list[i].floating := FALSE; list[i].signed := FALSE;
				C.PlaceScalar(a,FALSE,8,list[i].loc);
				INC(i); arg := arg.link; formal := formal.link
			ELSIF (formal # NIL) & ((p # NIL) & Foreign(p) & ForeignString(formal) OR CStringPointer(formal,arg)) THEN
				IF (i >= maxArgs) OR (~CStringPointer(formal,arg) & (StringWidth(arg) # Bytes(formal.typ.BaseTyp))) THEN
					Error("unsupported foreign string parameter"); RETURN -1
				END;
				IF StringNode(arg).class = nConst THEN
					StringLiteral(StringNode(arg),id,length); IF failed THEN RETURN -1 END;
					C.FreeValue(alloc,length)
				ELSE id := Address(StringNode(arg)); IF failed THEN RETURN -1 END
				END;
				list[i].id := id; list[i].floating := FALSE; list[i].signed := FALSE;
				C.PlaceScalar(a,FALSE,8,list[i].loc);
				INC(i); arg := arg.link; formal := formal.link
			ELSIF (p # NIL) & Foreign(p) & (formal # NIL) & ForeignArray(formal) THEN
				IF (i >= maxArgs) OR ~(arg.typ.comp IN {arr,openArr}) OR
					(arg.typ.BaseTyp # formal.typ.BaseTyp) THEN
					Error("unsupported foreign array parameter"); RETURN -1
				END;
				id := Address(arg); IF failed THEN RETURN -1 END;
				list[i].id := id; list[i].floating := FALSE; list[i].signed := FALSE;
				C.PlaceScalar(a,FALSE,8,list[i].loc);
				INC(i); arg := arg.link; formal := formal.link
			ELSIF (formal # NIL) & ExplicitArray(formal,arg) THEN
				IF i >= maxArgs-1 THEN Error("too many open array arguments"); RETURN -1 END;
				id := Expr(arg.left); IF failed THEN RETURN -1 END;
				list[i].id := id; list[i].floating := FALSE; list[i].signed := FALSE;
				C.PlaceScalar(a,FALSE,8,list[i].loc);
				INC(i); id := Expr(arg.right); IF failed THEN RETURN -1 END;
				r := C.ReadValue(alloc,id); ConvertInteger(arg.right.typ,T.int32typ,r); C.Unpin(alloc,id);
				list[i].id := id; list[i].floating := FALSE; list[i].signed := TRUE;
				C.PlaceScalar(a,FALSE,4,list[i].loc);
				INC(i); arg := arg.link; formal := formal.link
			ELSE
			IF (i >= maxArgs) OR (formal = NIL) OR ~(formal.mode IN {var,varPar}) OR
				~(Storage(formal.typ) OR OpenView(formal.typ)) OR ((formal.typ.form # arg.typ.form) & ~((formal.typ.form IN {T.Pointer,T.ProcTyp}) & (arg.typ.form = T.NilTyp)) &
					~((formal.typ.form = T.ProcTyp) & (arg.class = nProc)) & ~(Integral(formal.typ) & Integral(arg.typ)) &
					~((formal.mode = var) & Floating(formal.typ) & (Integral(arg.typ) OR
						(Floating(arg.typ) & (Width(arg.typ) < Width(formal.typ))))) &
					~(OpenView(formal.typ) & (StringWidth(arg) > 0)) & ~FixedStringParameter(formal,arg) & ~FixedStringDynamic(formal,arg) & ~FixedStringView(formal,arg) & ~ExplicitRecord(formal,arg)) THEN
				Error("unsupported parameter"); RETURN -1
			END;
			list[i].signed := FALSE;
			IF OpenView(formal.typ) THEN
				rank := formal.typ.n+1; rt := ArrayElement(formal.typ,rank);
				IF i+rank >= maxArgs THEN Error("too many open array arguments"); RETURN -1 END;
				(* A value formal receives SnapshotOpen below, never writes inline
				   literal bytes. IN formals can borrow the literal directly. *)
				IF (rank = 1) & ((formal.vis = inPar) OR (formal.mode = var)) & (StringNode(arg).class = nConst) &
					(((rt.form = T.Char8) & (StringWidth(arg) = 1)) OR ((rt.form = T.Char16) & (StringWidth(arg) = 2))) THEN
					StringLiteral(StringNode(arg),id,lens[0]); IF failed THEN RETURN -1 END
				ELSIF (rank = 1) & (arg.class = nDeref) & (arg.subcl = 1) &
					(RawView(StringNode(arg).typ) OR (StringNode(arg).typ.comp = arr) OR HeapView(StringNode(arg).typ)) &
					(StringWidth(arg) = Bytes(rt)) & (rt.form IN {T.Char8,T.Char16}) THEN
					StringView(arg,id,lens[0],size); IF failed THEN RETURN -1 END
				ELSE
					at := ArrayElement(arg.typ,rank);
					(* The frontend DynArrParCheck uses EqualType, not
                       descriptor identity. Anonymous pointers to the same
                       record can have distinct Struct objects. Preserve the
                       pointer representation and GC ownership as well. *)
                    IF (at # rt) & ~((at # NIL) & Integral(at) & Integral(rt) & (at.form = rt.form) & (Bytes(at) = Bytes(rt))) &
                        ~((at # NIL) & (at.form = T.Pointer) & (rt.form = T.Pointer) &
                           (at.sysflag = rt.sysflag) & (at.untagged = rt.untagged) &
                           Scalar(at) & Scalar(rt) & T.EqualType(at,rt)) &
                        ~((at # NIL) & (formal.mode = varPar) & (formal.vis = inPar) &
                           (rt = T.anyptrtyp) & (at.form = T.Pointer) &
                           Scalar(at) & Scalar(rt) & T.Extends(at,rt)) THEN
                        StdLog.String("open array formal "); StdLog.String(LONG(formal.name^));
                        StdLog.String(" actual form "); StdLog.Int(arg.typ.form);
                        StdLog.String(" class "); StdLog.Int(arg.class); StdLog.String(" subcl "); StdLog.Int(arg.subcl);
                        IF at # NIL THEN StdLog.String(" element "); StdLog.Int(at.form) END;
                        StdLog.String(" expected "); StdLog.Int(rt.form); StdLog.Ln;
                        Error("unsupported open array parameter"); RETURN -1
                    END;
					id := Address(arg); IF failed THEN RETURN -1 END;
					FOR k := 0 TO rank-1 DO
						lens[k] := ArrayLengthAt(arg,id,k); IF failed THEN RETURN -1 END
					END
				END;
				IF formal.mode = var THEN
					size := Layout(rt); IF failed THEN RETURN -1 END;
					count := C.NewValue(alloc,4,FALSE,FALSE); rc := C.WriteValue(alloc,count);
					C.LoadConstant(code,32,rc,1); C.Unpin(alloc,count);
					FOR k := 0 TO rank-1 DO
						rl := C.ReadValue(alloc,lens[k]); rc := C.ReadValue(alloc,count);
						C.CheckedMul(code,32,rc,rc,rl,16,17);
						C.Unpin(alloc,count); C.Unpin(alloc,lens[k])
					END;
					id := SnapshotOpen(id,count,size); IF failed THEN RETURN -1 END;
					C.FreeValue(alloc,count)
				END;
				list[i].id := id; list[i].floating := FALSE; list[i].signed := FALSE;
				C.PlaceScalar(a,FALSE,8,list[i].loc);
				FOR k := rank-1 TO 0 BY -1 DO
					INC(i); id := lens[k]; list[i].id := id;
					list[i].floating := FALSE; list[i].signed := FALSE;
					C.PlaceScalar(a,FALSE,4,list[i].loc)
				END
			ELSIF FixedStringView(formal,arg) THEN
				id := Address(StringNode(arg)); IF failed THEN RETURN -1 END;
				list[i].floating := FALSE; C.PlaceScalar(a,FALSE,8,list[i].loc)
			ELSIF FixedStringDynamic(formal,arg) THEN
				id := FixedStringDynamicCopy(arg,formal.typ,copies); IF failed THEN RETURN -1 END;
				list[i].floating := FALSE; C.PlaceScalar(a,FALSE,8,list[i].loc)
			ELSIF FixedStringParameter(formal,arg) THEN
				id := FixedStringCopy(arg,formal.typ,copies); IF failed THEN RETURN -1 END;
				list[i].floating := FALSE; C.PlaceScalar(a,FALSE,8,list[i].loc)
			ELSIF ExplicitRecord(formal,arg) THEN
				IF i >= maxArgs-1 THEN Error("too many tagged arguments"); RETURN -1 END;
				id := Expr(arg.left); IF failed THEN RETURN -1 END;
				list[i].id := id; list[i].floating := FALSE; C.PlaceScalar(a,FALSE,8,list[i].loc);
				INC(i); id := Expr(arg.right); IF failed THEN RETURN -1 END;
				list[i].floating := FALSE; C.PlaceScalar(a,FALSE,8,list[i].loc)
			ELSIF RecordParameter(formal) THEN
				IF (i >= maxArgs-1) OR (arg.typ.comp # rec) OR arg.typ.untagged THEN
					Error("unsupported tagged parameter"); RETURN -1
				END;
				id := Address(arg); IF failed THEN RETURN -1 END;
				list[i].id := id; list[i].floating := FALSE; C.PlaceScalar(a,FALSE,8,list[i].loc);
				INC(i); id := RecordDescriptor(arg,id); list[i].floating := FALSE; C.PlaceScalar(a,FALSE,8,list[i].loc)
			ELSIF formal.mode = varPar THEN
				IF ((formal.typ # arg.typ) & ~((formal.typ.form = arg.typ.form) & Scalar(formal.typ) & Scalar(arg.typ) & (Bytes(formal.typ) = Bytes(arg.typ)))) OR ((formal.typ.comp = rec) & ~formal.typ.untagged) THEN Error("unsupported VAR parameter type"); RETURN -1 END;
				id := Address(arg); list[i].floating := FALSE;
				C.PlaceScalar(a,FALSE,8,list[i].loc)
			ELSE
				IF Scalar(formal.typ) THEN
					id := Expr(arg); IF failed THEN RETURN -1 END;
					id := WidenFloat(id,arg.typ,formal.typ);
					IF Integral(arg.typ) & Integral(formal.typ) THEN
						r := C.ReadValue(alloc,id); ConvertInteger(arg.typ,formal.typ,r); C.Unpin(alloc,id)
					END;
					list[i].floating := Floating(formal.typ);
					C.PlaceScalar(a,list[i].floating,Bytes(formal.typ),list[i].loc)
				ELSE
					IF formal.typ # arg.typ THEN Error("unsupported aggregate conversion"); RETURN -1 END;
					size := Layout(formal.typ); IF failed THEN RETURN -1 END;
					IF (size < 0) OR (size > 30000) THEN Error("oversized aggregate argument"); RETURN -1 END;
					id := Address(arg); IF failed THEN RETURN -1 END;
					bytes := (MAX(1,size)+15) DIV 16*16;
					IF copies > 30000-bytes THEN Error("oversized aggregate argument area"); RETURN -1 END;
					C.AdjustSP(code,TRUE,bytes); INC(copies,bytes);
					dest := AddressValue(); r := C.WriteValue(alloc,dest);
					C.Emit(code,L.AddSubImm(64,FALSE,FALSE,r,L.sp,0,0));
					j := C.ReadValue(alloc,id); C.CopyAggregate(code,j,r,size,17);
					C.Unpin(alloc,id); C.FreeValue(alloc,id);
					C.Unpin(alloc,dest); id := dest; list[i].floating := FALSE;
					C.PlaceScalar(a,FALSE,8,list[i].loc)
				END
			END;
			IF failed THEN RETURN -1 END;
			list[i].id := id; list[i].signed := Signed(formal.typ);
			IF (p # NIL) & (p.mode = method) & (formal = p.link) THEN
				rt := RecordType(formal.typ); IF failed THEN RETURN -1 END;
				IF n.left.subcl = 1 THEN
					rt := RecordType(arg.typ); IF failed THEN RETURN -1 END;
					rt := rt.BaseTyp;
					IF rt = NIL THEN Error("missing superclass"); RETURN -1 END
				END;
				IF n.left.subcl # 0 THEN
					IF formal.typ.form = T.Pointer THEN
						r := C.ReadValue(alloc,id); C.CheckNotNil(code,r,203); C.Unpin(alloc,id)
					END;
					tag := C.NewValue(alloc,8,FALSE,FALSE); r := C.WriteValue(alloc,tag);
					LiteralAddress(E.TypeObj(rt),0,r); C.Unpin(alloc,tag)
				ELSIF formal.typ.form = T.Pointer THEN
					tag := PointerDescriptor(id,arg.typ); IF failed THEN RETURN -1 END
				ELSE
					(* Receiver pair contains the actual address and dynamic tag. *)
					IF ExplicitRecord(formal,arg) THEN
						tag := C.NewValue(alloc,8,FALSE,FALSE); r := C.WriteValue(alloc,tag);
						dest := C.ReadValue(alloc,id); C.Move(code,64,r,dest);
						C.Unpin(alloc,id); C.Unpin(alloc,tag)
					ELSE tag := RecordDescriptor(arg,list[i-1].id); IF failed THEN RETURN -1 END
					END
				END;
				r := C.ReadValue(alloc,tag);
				callee := C.NewValue(alloc,8,FALSE,FALSE); dest := C.WriteValue(alloc,callee);
				C.MethodAddress(code,r,p.num,dest,16);
				C.Unpin(alloc,tag); C.FreeValue(alloc,tag); C.Unpin(alloc,callee)
			END;
			INC(i); arg := arg.link; formal := formal.link
			END
		END;
		IF formal # NIL THEN Error("missing parameter"); RETURN -1 END;
		C.FlushValues(alloc); bytes := C.StackArgBytes(a); C.AdjustSP(code,TRUE,bytes);
		FOR j := 0 TO i-1 DO
			id := list[j].id; r := C.ReadValue(alloc,id);
			C.PassScalar(code,list[j].loc,list[j].floating,list[j].signed,r,16);
			C.Unpin(alloc,id)
		END;
		IF callee >= 0 THEN
			C.Memory(code,TRUE,FALSE,8,16,L.fp,C.ValueHome(alloc,callee),17);
			C.Emit(code,L.BranchReg(TRUE,16)); C.FreeValue(alloc,callee)
		ELSE
			IF p.mnolev > 0 THEN FrameBase(p.mnolev,8) END;
			IF p.mnolev < 0 THEN LiteralAddress(p,0,16); C.Emit(code,L.BranchReg(TRUE,16))
			ELSE C.CallLabel(code,p.adr)
			END
		END;
		C.Memory(code,TRUE,FALSE,8,16,L.fp,C.ValueHome(alloc,savedSP),17);
		C.Emit(code,L.AddSubImm(64,FALSE,FALSE,L.sp,16,0,0));
		C.FreeValue(alloc,savedSP);
		(* Homes of pointer arguments stay live throughout the call. *)
		FOR j := 0 TO i-1 DO C.FreeValue(alloc,list[j].id) END;
		IF discard THEN RETURN -1 END;
		IF ~Scalar(n.typ) THEN Error("unsupported result"); RETURN -1 END;
		id := Make(n.typ); r := C.WriteValue(alloc,id);
		IF Floating(n.typ) THEN C.Emit(code,L.FloatMove(Width(n.typ),r,0))
		ELSE C.Move(code,Width(n.typ),r,0);
			IF Bytes(n.typ) < 4 THEN
				IF Signed(n.typ) THEN C.Emit(code,L.SignExtend(32,Bytes(n.typ)*8,r,r))
				ELSE C.Emit(code,L.ZeroExtend(32,Bytes(n.typ)*8,r,r))
				END
			END
		END;
		C.Unpin(alloc,id); RETURN id
	END Call;

	PROCEDURE Condition (op: INTEGER; fp: BOOLEAN): INTEGER;
	BEGIN
		CASE op OF
		| eql: RETURN L.eq | neq: RETURN L.ne
		| lss: IF fp THEN RETURN L.mi ELSE RETURN L.lt END
		| leq: IF fp THEN RETURN L.ls ELSE RETURN L.le END
		| gtr: RETURN L.gt | geq: RETURN L.ge
		ELSE Error("unsupported comparison"); RETURN L.eq
		END
	END Condition;

	PROCEDURE CompareString(n: T.Node): INTEGER;
		VAR a,b,al,bl,aw,bw,ra,rb,rl,rs,id,r,loop,done: INTEGER;
	BEGIN
		StringView(n.left,a,al,aw); IF failed THEN RETURN -1 END;
		StringView(n.right,b,bl,bw); IF failed THEN RETURN -1 END;
		ra := C.ReadValue(alloc,a); rb := C.ReadValue(alloc,b);
		rl := C.ReadValue(alloc,al); rs := C.ReadValue(alloc,bl);
		id := Make(n.typ); r := C.WriteValue(alloc,id);
		loop := C.NewLabel(code); done := C.NewLabel(code); C.Bind(code,loop);
		CheckStringCount(rl); CheckStringCount(rs);
		C.Memory(code,TRUE,FALSE,aw,16,ra,0,17);
		C.Memory(code,TRUE,FALSE,bw,17,rb,0,16);
		C.Compare(code,32,16,17); C.JumpCond(code,L.ne,done);
		C.JumpZero(code,32,16,done,FALSE);
		StringStep(ra,rl,aw); StringStep(rb,rs,bw); C.Jump(code,loop);
		C.Bind(code,done);
		C.LoadConstant(code,32,16,1); C.Emit(code,L.Select(32,r,16,L.zr,Condition(n.subcl,FALSE)));
		ReleaseString(a,al); ReleaseString(b,bl); C.Unpin(alloc,id); RETURN id
	END CompareString;

	PROCEDURE CheckSetIndex(index,width: INTEGER);
	BEGIN C.LoadConstant(code,width,16,32); C.Compare(code,width,index,16); C.TrapUnless(code,L.lo,134)
	END CheckSetIndex;

	PROCEDURE SetBit(index, width, dest: INTEGER);
	BEGIN
		CheckSetIndex(index,width);
		C.LoadConstant(code,32,16,1); C.Emit(code,L.ShiftReg(32,L.lsl,dest,16,index))
	END SetBit;

	PROCEDURE Shift(op,w,cw,rd,a,b: INTEGER);
		VAR right,done,kind: INTEGER;
	BEGIN
		C.LoadConstant(code,cw,16,w-1); C.Compare(code,cw,b,16); C.TrapUnless(code,L.le,134);
		C.LoadConstant(code,cw,16,1-w); C.Compare(code,cw,b,16); C.TrapUnless(code,L.ge,134);
		C.LoadConstant(code,cw,16,0); C.Compare(code,cw,b,16);
		right := C.NewLabel(code); done := C.NewLabel(code); C.JumpCond(code,L.lt,right);
		IF op = rot THEN
			C.Emit(code,L.AddSubReg(cw,TRUE,FALSE,16,L.zr,b,L.lsl,0));
			C.Emit(code,L.ShiftReg(w,L.ror,rd,a,16))
		ELSE
			C.Emit(code,L.ShiftReg(w,L.lsl,rd,a,b));
			IF (op = ash) & (arithmeticChecks IN compileOptions) THEN
				C.Emit(code,L.ShiftReg(w,L.asr,17,rd,b)); C.Compare(code,w,17,a); C.TrapUnless(code,L.eq,138)
			END
		END;
		C.Jump(code,done); C.Bind(code,right);
		C.Emit(code,L.AddSubReg(cw,TRUE,FALSE,16,L.zr,b,L.lsl,0));
		IF op = ash THEN kind := L.asr ELSIF op = lsh THEN kind := L.lsr ELSE kind := L.ror END;
		C.Emit(code,L.ShiftReg(w,kind,rd,a,16)); C.Bind(code,done)
	END Shift;

	(* AST opcodes can exceed the SET domain (e.g. MAX=35). *)
	PROCEDURE Dyadic (n: T.Node): INTEGER;
		VAR a,b,d,r1,r2,rd,extra,re,w,cond,done: INTEGER; fp: BOOLEAN;
	BEGIN
		IF (((n.subcl = eql) OR (n.subcl = neq) OR (n.subcl = lss) OR (n.subcl = leq) OR (n.subcl = gtr) OR (n.subcl = geq))) & (StringWidth(n.left) > 0) & (StringWidth(n.right) > 0) THEN RETURN CompareString(n) END;
		a := Expr(n.left); IF failed THEN RETURN -1 END;
		IF ((n.subcl = and) OR (n.subcl = or)) THEN
			(* Left result is a stable home on both paths, and right is
			   evaluated only when needed. Other live values are flushed. *)
			C.FlushValues(alloc);
			C.Memory(code,TRUE,FALSE,8,17,L.fp,C.ValueHome(alloc,a),16);
			done := C.NewLabel(code); C.JumpZero(code,32,17,done,n.subcl = or);
			b := Expr(n.right); IF failed THEN RETURN -1 END;
			r2 := C.ReadValue(alloc,b); rd := C.WriteValue(alloc,a);
			C.Move(code,32,rd,r2); C.Unpin(alloc,b); C.Unpin(alloc,a); C.FreeValue(alloc,b);
			C.FlushValues(alloc); C.Bind(code,done); RETURN a
		END;
		b := Expr(n.right); IF failed THEN RETURN -1 END;
		IF (n.left.typ.form # n.right.typ.form) & ~(((n.subcl = member) OR (n.subcl = ash) OR (n.subcl = lsh) OR (n.subcl = rot) OR (n.subcl = bit))) &
			~((n.left.typ.form IN {T.Pointer,T.NilTyp,T.ProcTyp}) & (n.right.typ.form IN {T.Pointer,T.NilTyp,T.ProcTyp})) THEN
			Error("mixed operand types"); RETURN -1
		END;
		IF (n.left.typ.form IN {T.Pointer,T.NilTyp,T.ProcTyp}) & ~(((n.subcl = eql) OR (n.subcl = neq) OR (n.subcl = bit))) THEN
			Error("unsupported pointer operator"); RETURN -1
		END;
		fp := Floating(n.left.typ); w := Width(n.left.typ);
		r1 := C.ReadValue(alloc,a); r2 := C.ReadValue(alloc,b);
		d := Make(n.typ); rd := C.WriteValue(alloc,d);
		IF n.subcl = bit THEN
			(* Address a byte of the bit string using a signed bit offset. *)
			IF Width(n.right.typ) = 32 THEN C.Emit(code,L.SignExtend(64,32,16,r2))
			ELSE C.Move(code,64,16,r2) END;
			C.Emit(code,L.ShiftImm(64,L.asr,16,16,3));
			C.Emit(code,L.AddExtended(FALSE,FALSE,17,r1,16));
			C.Memory(code,TRUE,FALSE,1,rd,17,0,16);
			C.LoadConstant(code,32,16,7);
			C.Emit(code,L.LogicalReg(32,L.and,FALSE,16,r2,16,L.lsl,0));
			C.Emit(code,L.ShiftReg(32,L.lsr,rd,rd,16));
			C.LoadConstant(code,32,16,1);
			C.Emit(code,L.LogicalReg(32,L.and,FALSE,rd,rd,16,L.lsl,0))
		ELSIF n.subcl = member THEN
			(* x IN s is FALSE, not a trap, when x is outside 0..MAX(SET): the
			   original frameworks rely on it (e.g. TextControllers mode = none).
			   INCL/EXCL keep their range trap in SetBit. The flags from the
			   unsigned compare survive the following non-flag-setting moves. *)
			C.LoadConstant(code,w,16,32); C.Compare(code,w,r1,16);
			C.Emit(code,L.ShiftReg(32,L.lsr,rd,r2,r1));
			C.LoadConstant(code,32,16,1); C.Emit(code,L.LogicalReg(32,L.and,FALSE,rd,rd,16,L.lsl,0));
			C.Emit(code,L.Select(32,rd,rd,L.zr,L.lo))
		ELSIF (n.typ.form = T.Set) & (((n.subcl = plus) OR (n.subcl = minus) OR (n.subcl = times) OR (n.subcl = slash))) THEN
			CASE n.subcl OF
			| plus: cond := L.orr
			| minus,times: cond := L.and
			| slash: cond := L.eor
			END;
			C.Emit(code,L.LogicalReg(32,cond,n.subcl = minus,rd,r1,r2,L.lsl,0))
		ELSIF ((n.subcl = ash) OR (n.subcl = lsh) OR (n.subcl = rot)) THEN
			IF (Bytes(n.left.typ) < 4) & (n.subcl # ash) THEN Error("unsupported narrow logical shift")
			ELSE Shift(n.subcl,w,Width(n.right.typ),rd,r1,r2)
			END
		ELSIF ((n.subcl = min) OR (n.subcl = max)) & ~fp THEN
			C.Compare(code,w,r1,r2);
			IF n.subcl = min THEN cond := L.le ELSE cond := L.ge END;
			C.Emit(code,L.Select(w,rd,r1,r2,cond))
		ELSIF ((n.subcl = eql) OR (n.subcl = neq) OR (n.subcl = lss) OR (n.subcl = leq) OR (n.subcl = gtr) OR (n.subcl = geq)) THEN
			cond := Condition(n.subcl,fp);
			IF fp THEN C.Emit(code,L.FloatCompare(w,r1,r2)) ELSE C.Compare(code,w,r1,r2) END;
			C.LoadConstant(code,32,16,1); C.Emit(code,L.Select(32,rd,16,L.zr,cond))
		ELSIF fp THEN
			CASE n.subcl OF
			| min: C.Emit(code,L.FloatBinary(w,L.fmin,rd,r1,r2))
			| max: C.Emit(code,L.FloatBinary(w,L.fmax,rd,r1,r2))
			| plus: C.Emit(code,L.FloatBinary(w,L.fadd,rd,r1,r2))
			| minus: C.Emit(code,L.FloatBinary(w,L.fsub,rd,r1,r2))
			| times: C.Emit(code,L.FloatBinary(w,L.fmul,rd,r1,r2))
			| slash: C.Emit(code,L.FloatBinary(w,L.fdiv,rd,r1,r2))
			ELSE Error("unsupported floating operator")
			END
		ELSE
			CASE n.subcl OF
			| plus,minus: IntegerAddSub(w,n.subcl = minus,rd,r1,r2)
			| times: IntegerMul(w,rd,r1,r2)
			| msk: C.Emit(code,L.LogicalReg(w,L.and,TRUE,rd,r1,r2,L.lsl,0))
			| div,mod:
				extra := Make(n.typ); re := C.WriteValue(alloc,extra);
				IF n.subcl = div THEN C.DivideFloor(code,w,rd,re,r1,r2,16)
				ELSE C.DivideFloor(code,w,re,rd,r1,r2,16)
				END;
				C.Unpin(alloc,extra); C.FreeValue(alloc,extra)
			ELSE Error("unsupported integer operator")
			END
		END;
		IF ~Floating(n.typ) THEN Fit(n.typ,w,rd) END;
		C.Unpin(alloc,a); C.Unpin(alloc,b); C.Unpin(alloc,d);
		C.FreeValue(alloc,a); C.FreeValue(alloc,b); RETURN d
	END Dyadic;

	PROCEDURE Expr (n: T.Node): INTEGER;
		VAR id,r,a,ra,w,tmp,bound,rt,rb,done: INTEGER; item: L.Item; t: T.Struct;
	BEGIN
		IF failed THEN RETURN -1 END;
		IF n = NIL THEN Error("missing expression"); RETURN -1 END;
		IF n.class = nProc THEN
			IF ~objectMode OR (n.obj = NIL) OR ~(n.obj.mode IN {localProc,exportedProc}) OR
				(n.obj.mnolev > 0) OR (n.obj.sysflag # 0) THEN Error("unsupported procedure value"); RETURN -1 END;
			id := C.NewValue(alloc,8,FALSE,FALSE); r := C.WriteValue(alloc,id);
			LiteralAddress(n.obj,0,r); C.Unpin(alloc,id); RETURN id
		END;
		IF ~Scalar(n.typ) THEN
			StdLog.String("expression class "); StdLog.Int(n.class);
			IF n.typ # NIL THEN StdLog.String(" form "); StdLog.Int(n.typ.form); StdLog.String(" comp "); StdLog.Int(n.typ.comp) END;
			StdLog.Ln; Error("unsupported expression type"); RETURN -1
		END;
		t := n.typ; w := Width(t);
		CASE n.class OF
		| nConst:
			id := Make(t); r := C.WriteValue(alloc,id);
			L.Constant(Constant(n),Bytes(t),Floating(t),Signed(t),item);
			C.LoadItem(code,item,r,16); C.Unpin(alloc,id); RETURN id
		| nVar,nVarPar,nField,nDeref,nIndex: RETURN ReadDesignator(n)
		| nDy:
			IF n.subcl = len THEN
				IF (n.right.class # nConst) OR (n.right.conval.intval < 0) OR (n.right.conval.intval > 16) THEN
					Error("unsupported array dimension"); RETURN -1
				END;
				IF (n.left.class = nDeref) & (n.left.subcl = 1) THEN
					StringView(n.left,a,id,w); IF failed THEN RETURN -1 END;
					C.FreeValue(alloc,a); r := C.ReadValue(alloc,id);
					C.Emit(code,L.AddSubImm(32,TRUE,FALSE,r,r,1,0)); C.Unpin(alloc,id); RETURN id
				END;
				RETURN ArrayLength(n.left,n.right.conval.intval)
			END;
			RETURN Dyadic(n)
		| nComp: Statements(n.left,-1); IF failed THEN RETURN -1 END; RETURN Expr(n.right)
		| nGuard,nEguard:
			IF ~objectMode OR (n.typ.form # T.Pointer) THEN Error("unsupported pointer guard"); RETURN -1 END;
			id := Expr(n.left); IF failed THEN RETURN -1 END;
			tmp := PointerDescriptor(id,n.left.typ); IF failed THEN RETURN -1 END;
			CheckTag(tmp,n.typ,n.class = nEguard); RETURN id
		| nCall: RETURN Call(n,FALSE)
		| nRange:
			a := Expr(n.left); IF failed THEN RETURN -1 END;
			tmp := Expr(n.right); IF failed THEN RETURN -1 END;
			ra := C.ReadValue(alloc,a); rt := C.ReadValue(alloc,tmp);
			id := Make(t); r := C.WriteValue(alloc,id);
			CheckSetIndex(ra,Width(n.left.typ)); CheckSetIndex(rt,Width(n.right.typ));
			C.LoadConstant(code,32,16,-1); C.Emit(code,L.ShiftReg(32,L.lsl,r,16,ra));
			C.LoadConstant(code,32,16,-2); C.Emit(code,L.ShiftReg(32,L.lsl,16,16,rt));
			C.Emit(code,L.LogicalReg(32,L.and,TRUE,r,r,16,L.lsl,0));
			C.Unpin(alloc,a); C.FreeValue(alloc,a); C.Unpin(alloc,tmp); C.FreeValue(alloc,tmp);
			C.Unpin(alloc,id); RETURN id
		| nMon:
			IF n.subcl = adr THEN
				IF n.left.class = nProc THEN
					IF CallbackSignature(n.left.obj) THEN
						id:=AddressValue(); r:=C.WriteValue(alloc,id);
						LiteralAddress(n.left.obj,0,r); C.Unpin(alloc,id); RETURN id
					END;
					RETURN Expr(n.left)
				ELSIF n.left.class = nType THEN
					IF ~objectMode OR n.left.obj.typ.untagged THEN Error("unsupported descriptor address"); RETURN -1 END;
					id := Make(n.typ); r := C.WriteValue(alloc,id);
					LiteralAddress(E.TypeObj(n.left.obj.typ),0,r); C.Unpin(alloc,id); RETURN id
				ELSE RETURN Address(n.left)
				END
			END;
			IF n.subcl = is THEN
				IF ~objectMode THEN Error("unsupported type test"); RETURN -1 END;
				t := RecordType(n.obj.typ); IF failed THEN RETURN -1 END;
				IF n.left.typ.form = T.Pointer THEN
					a := Expr(n.left); IF failed THEN RETURN -1 END;
					tmp := PointerDescriptor(a,n.left.typ)
				ELSE
					a := Address(n.left); IF failed THEN RETURN -1 END;
					tmp := RecordDescriptor(n.left,a)
				END;
				IF failed THEN RETURN -1 END;
				C.FreeValue(alloc,a);
				ra := C.ReadValue(alloc,tmp); id := Make(n.typ); r := C.WriteValue(alloc,id);
				C.Memory(code,TRUE,FALSE,8,ra,ra,24+8*t.extlev,16);
				LiteralAddress(E.TypeObj(t),0,16);
				C.Compare(code,64,ra,16); C.LoadConstant(code,32,16,1);
				C.Emit(code,L.Select(32,r,16,L.zr,L.eq));
				C.Unpin(alloc,tmp); C.FreeValue(alloc,tmp); C.Unpin(alloc,id); RETURN id
			END;
			(* The LP64 host frontend still wraps SYSTEM.TYP in an INTEGER
			   conversion. Recover the descriptor only in its address-valued VAL. *)
			IF (n.subcl = val) & (Bytes(t) = 8) & (n.left.class = nMon) THEN
				IF n.left.subcl = typOf THEN RETURN Expr(n.left)
				ELSIF (n.left.subcl = conv) & (n.left.left.class = nMon) & (n.left.left.subcl = adr) &
					(n.left.left.left.class = nType) THEN RETURN Expr(n.left.left)
				END
			END;
			IF n.subcl = typOf THEN
				a := Address(n.left); IF failed THEN RETURN -1 END;
				id := RecordDescriptor(n.left,a); IF failed THEN RETURN -1 END;
				C.FreeValue(alloc,a); RETURN id
			END;
			(* A same-sized byte array is an addressable bit source, not an FP conversion. *)
			IF (n.subcl = val) & ByteArray(n.left.typ) THEN
				IF ~BitScalar(t) OR (Layout(n.left.typ) # Bytes(t)) THEN
					Error("unsupported aggregate SYSTEM.VAL"); RETURN -1
				END;
				a := Address(n.left); IF failed THEN RETURN -1 END;
				ra := C.ReadValue(alloc,a); id := Make(t); r := C.WriteValue(alloc,id);
				L.MemoryItem(ra,0,Bytes(t),Floating(t),Signed(t),item);
				C.LoadItem(code,item,r,16); C.Unpin(alloc,a); C.FreeValue(alloc,a);
				C.Unpin(alloc,id); RETURN id
			END;
			a := Expr(n.left); IF failed THEN RETURN -1 END;
			ra := C.ReadValue(alloc,a); id := Make(t); r := C.WriteValue(alloc,id);
			CASE n.subcl OF
			| minus,abs:
				IF Floating(t) THEN
					C.Emit(code,L.FloatBits(FALSE,w,16,ra));
					IF w = 64 THEN C.LoadConstant(code,64,17,MIN(LONGINT))
					ELSE C.LoadConstant(code,32,17,80000000H) END;
					IF n.subcl = minus THEN C.Emit(code,L.LogicalReg(w,L.eor,FALSE,16,16,17,L.lsl,0))
					ELSE C.Emit(code,L.LogicalReg(w,L.and,TRUE,16,16,17,L.lsl,0))
					END;
					C.Emit(code,L.FloatBits(TRUE,w,r,16))
				ELSIF n.subcl = abs THEN
					C.Move(code,w,r,ra); C.LoadConstant(code,w,16,0); C.Compare(code,w,ra,16);
					done := C.NewLabel(code); C.JumpCond(code,L.ge,done);
					IntegerAddSub(w,TRUE,r,16,ra); C.Bind(code,done)
				ELSIF t.form = T.Set THEN C.Emit(code,L.LogicalReg(32,L.orr,TRUE,r,L.zr,ra,L.lsl,0))
				ELSE C.LoadConstant(code,w,16,0); IntegerAddSub(w,TRUE,r,16,ra)
				END
			| cap: C.LoadConstant(code,32,16,32); C.Emit(code,L.LogicalReg(32,L.and,TRUE,r,ra,16,L.lsl,0))
			| bit: SetBit(ra,Width(n.left.typ),r)
			| not,odd:
				C.LoadConstant(code,32,16,1);
				IF n.subcl = not THEN C.Emit(code,L.LogicalReg(32,L.eor,FALSE,r,ra,16,L.lsl,0))
				ELSE C.Emit(code,L.LogicalReg(32,L.and,FALSE,r,ra,16,L.lsl,0))
				END
			| val:
				IF Bytes(t) # Bytes(n.left.typ) THEN Error("unsupported SYSTEM.VAL size change")
				ELSIF Floating(t) # Floating(n.left.typ) THEN C.Emit(code,L.FloatBits(Floating(t),w,r,ra))
				ELSIF Floating(t) THEN C.Emit(code,L.FloatMove(w,r,ra))
				ELSE
					C.Move(code,w,r,ra);
					IF Bytes(t) < 4 THEN
						IF Signed(t) THEN C.Emit(code,L.SignExtend(32,Bytes(t)*8,r,r))
						ELSE C.Emit(code,L.ZeroExtend(32,Bytes(t)*8,r,r))
						END
					END
				END
			| conv:
				IF Floating(t) & ~Floating(n.left.typ) THEN
					C.Emit(code,L.FloatConvert(TRUE,Width(n.left.typ),w,r,ra))
				ELSIF Floating(t) & Floating(n.left.typ) THEN
					IF w = Width(n.left.typ) THEN C.Emit(code,L.FloatMove(w,r,ra))
					ELSIF w = 64 THEN C.Emit(code,L.FloatResize(TRUE,r,ra))
					ELSE
						bound := Make(n.left.typ); rb := C.WriteValue(alloc,bound);
						C.CheckedFloatResize(code,r,ra,rb,16);
						C.Unpin(alloc,bound); C.FreeValue(alloc,bound)
					END
				ELSIF ~Floating(t) & Floating(n.left.typ) THEN
					tmp := Make(n.left.typ); bound := Make(n.left.typ);
					rt := C.WriteValue(alloc,tmp); rb := C.WriteValue(alloc,bound);
					C.CheckedFloatToInt(code,Width(n.left.typ),w,r,ra,rt,rb,16,TRUE);
					Fit(t,w,r); C.Unpin(alloc,tmp); C.Unpin(alloc,bound);
					C.FreeValue(alloc,tmp); C.FreeValue(alloc,bound)
				ELSIF Integral(n.left.typ) & Integral(t) THEN
					C.Move(code,Width(n.left.typ),r,ra); ConvertInteger(n.left.typ,t,r)
				ELSIF (w = 64) & (Width(n.left.typ) = 32) THEN C.Emit(code,L.SignExtend(64,32,r,ra))
				ELSIF (w = 32) & (Width(n.left.typ) = 64) THEN
					C.CheckNarrow(code,64,32,ra,16,TRUE); C.Move(code,32,r,ra)
				ELSE C.Move(code,w,r,ra)
				END
			ELSE Error("unsupported unary operator")
			END;
			IF ~Floating(t) & (n.subcl # conv) & (n.subcl # val) THEN Fit(t,w,r) END;
			C.Unpin(alloc,a); C.Unpin(alloc,id); C.FreeValue(alloc,a); RETURN id
		ELSE Error("unsupported expression node"); RETURN -1
		END
	END Expr;

	PROCEDURE BranchFalse (n: T.Node; label: INTEGER);
		VAR a,r: INTEGER;
	BEGIN
		a := Expr(n); IF failed THEN RETURN END;
		r := C.ReadValue(alloc,a); C.JumpZero(code,32,r,label,FALSE);
		C.Unpin(alloc,a); C.FreeValue(alloc,a)
	END BranchFalse;

	PROCEDURE IfParts (b,other: T.Node; exit,done: INTEGER; withtrap: BOOLEAN);
		VAR next: INTEGER;
	BEGIN
		WHILE (b # NIL) & ~failed DO
			next := C.NewLabel(code); BranchFalse(b.left,next);
			Statements(b.right,exit); C.Jump(code,done); C.Bind(code,next); b := b.link
		END;
		IF withtrap THEN C.Emit(code,L.Trap(129)) ELSE Statements(other,exit) END
	END IfParts;

	PROCEDURE CaseStatement(n: T.Node; exit: INTEGER);
		VAR value,r,done,miss: INTEGER; b,lab: T.Node; first,last,branch: CaseBranch;
	BEGIN
		IF ~Integral(n.left.typ) OR (Bytes(n.left.typ) > 4) THEN Error("unsupported CASE selector"); RETURN END;
		value := Expr(n.left); IF failed THEN RETURN END;
		r := C.ReadValue(alloc,value); done := C.NewLabel(code); first := NIL; last := NIL;
		b := n.right.left;
		WHILE b # NIL DO
			NEW(branch); branch.node := b; branch.target := C.NewLabel(code); branch.next := NIL;
			IF first = NIL THEN first := branch ELSE last.next := branch END; last := branch;
			lab := b.left;
			WHILE lab # NIL DO
				C.LoadConstant(code,32,16,lab.conval.intval); C.Compare(code,32,r,16);
				IF lab.conval.intval = lab.conval.intval2 THEN C.JumpCond(code,L.eq,branch.target)
				ELSE
					miss := C.NewLabel(code); C.JumpCond(code,L.lt,miss);
					C.LoadConstant(code,32,16,lab.conval.intval2); C.Compare(code,32,r,16);
					C.JumpCond(code,L.le,branch.target); C.Bind(code,miss)
				END;
				lab := lab.link
			END;
			b := b.link
		END;
		C.Unpin(alloc,value); C.FreeValue(alloc,value);
		IF n.right.conval.setval # {} THEN Statements(n.right.right,exit)
		ELSE C.Emit(code,L.Trap(130))
		END;
		C.Jump(code,done);
		branch := first;
		WHILE (branch # NIL) & ~failed DO
			C.Bind(code,branch.target); Statements(branch.node.right,exit);
			C.Jump(code,done); branch := branch.next
		END;
		C.Bind(code,done)
	END CaseStatement;

	PROCEDURE CopyBytes (source, dest: INTEGER);
	(* Consume both address registers. No safepoints during the copy. *)
		VAR forward, loop, done: INTEGER;
	BEGIN
		forward := C.NewLabel(code); loop := C.NewLabel(code); done := C.NewLabel(code);
		C.JumpZero(code,64,16,done,FALSE);
		C.Compare(code,64,dest,source); C.JumpCond(code,L.eq,done); C.JumpCond(code,L.lo,forward);
		C.Emit(code,L.AddExtended(FALSE,FALSE,source,source,16));
		C.Emit(code,L.AddExtended(FALSE,FALSE,dest,dest,16));
		C.Bind(code,loop);
		C.Emit(code,L.AddSubImm(64,TRUE,FALSE,source,source,1,0));
		C.Emit(code,L.AddSubImm(64,TRUE,FALSE,dest,dest,1,0));
		C.Memory(code,TRUE,FALSE,1,17,source,0,16);
		C.Memory(code,FALSE,FALSE,1,17,dest,0,16);
		C.Emit(code,L.AddSubImm(64,TRUE,FALSE,16,16,1,0));
		C.JumpZero(code,64,16,loop,TRUE); C.Jump(code,done);
		C.Bind(code,forward); loop := C.NewLabel(code); C.Bind(code,loop);
		C.Memory(code,TRUE,FALSE,1,17,source,0,16);
		C.Memory(code,FALSE,FALSE,1,17,dest,0,16);
		C.Emit(code,L.AddSubImm(64,FALSE,FALSE,source,source,1,0));
		C.Emit(code,L.AddSubImm(64,FALSE,FALSE,dest,dest,1,0));
		C.Emit(code,L.AddSubImm(64,TRUE,FALSE,16,16,1,0));
		C.JumpZero(code,64,16,loop,TRUE); C.Bind(code,done)
	END CopyBytes;

	PROCEDURE Copy (source,dest,bytes: INTEGER);
	BEGIN C.LoadConstant(code,64,16,bytes); CopyBytes(source,dest)
	END Copy;

	PROCEDURE SystemMove(n: T.Node);
		VAR a,d,cnt,ra,rd,r: INTEGER;
	BEGIN
		a := Expr(n.right); IF failed THEN RETURN END;
		d := Expr(n.left); IF failed THEN RETURN END;
		cnt := Expr(n.right.link); IF failed THEN RETURN END;
		ra := C.ReadValue(alloc,a); rd := C.ReadValue(alloc,d); r := C.ReadValue(alloc,cnt);
		C.LoadConstant(code,Width(n.right.link.typ),16,0);
		C.Compare(code,Width(n.right.link.typ),r,16); C.TrapUnless(code,L.ge,134);
		IF Width(n.right.link.typ) = 64 THEN C.Move(code,64,16,r) ELSE C.Move(code,32,16,r) END;
		CopyBytes(ra,rd);
		C.Unpin(alloc,cnt); C.FreeValue(alloc,cnt); C.Unpin(alloc,a); C.FreeValue(alloc,a);
		C.Unpin(alloc,d); C.FreeValue(alloc,d)
	END SystemMove;

	PROCEDURE AllocateObject(n: T.Node);
		VAR t,el: T.Struct; value,dst,r,rd,length,tag,dim,done,fact,i,total,rt: INTEGER;
			lengths: ARRAY 16 OF INTEGER; arg: T.Node; descriptor: BOOLEAN;
	BEGIN
		t := n.left.typ.BaseTyp;
		IF ~objectMode OR (n.left.typ.form # T.Pointer) OR (t = NIL) OR t.untagged THEN
			Error("unsupported NEW"); RETURN
		END;
		length := -1; total := -1; dim := 0;
		IF t.comp = rec THEN
			IF (n.right # NIL) OR DevCPLP64.ContainsIPtrs(t) THEN Error("unsupported NEW record"); RETURN END;
			C.FlushValues(alloc);
			LiteralAddress(E.TypeObj(t),0,0);
			LiteralAddress(E.KNewRec,0,16)
		ELSIF (t.comp = arr) OR HeapView(t) THEN
			el := t; fact := 1; descriptor := FALSE;
			WHILE el.comp = openArr DO INC(dim); el := el.BaseTyp END;
			WHILE el.comp = arr DO
				IF (el.n <= 0) OR (fact > MAX(INTEGER) DIV el.n) THEN Error("array element count overflow"); RETURN END;
				fact := fact*el.n; el := el.BaseTyp
			END;
			IF el.comp = rec THEN
				IF el.untagged OR DevCPLP64.ContainsIPtrs(el) THEN Error("unsupported record array element"); RETURN END;
				descriptor := TRUE
			ELSIF ~Scalar(el) OR (el.form = T.NilTyp) OR (el.sysflag = interface) THEN Error("unsupported NEW array element"); RETURN
			ELSE
				CASE el.form OF
				| T.Pointer: IF el.untagged THEN tag := 12 ELSE tag := 0 END
				| T.Byte,T.Char8: tag := 1
				| T.Int16: tag := 2
				| T.Int8: tag := 3
				| T.Set: tag := 6
				| T.Char16: tag := 9
				| T.ProcTyp: tag := 11
				| T.Int32: tag := 4
				| T.Int64: tag := 10
				| T.Bool: tag := 5
				| T.Real32: tag := 7
				| T.Real64: tag := 8
				ELSE Error("unsupported NEW array element"); RETURN
				END
			END;
			IF dim > 16 THEN Error("too many NEW dimensions"); RETURN END;
			total := C.NewValue(alloc,4,FALSE,FALSE); rt := C.WriteValue(alloc,total);
			C.LoadConstant(code,32,rt,fact); C.Unpin(alloc,total);
			arg := n.right;
			FOR i := 0 TO dim-1 DO
				IF (arg = NIL) OR ~Signed(arg.typ) OR (Width(arg.typ) # 32) THEN Error("unsupported NEW dimensions"); RETURN END;
				length := Expr(arg); IF failed THEN RETURN END;
				lengths[i] := length; r := C.ReadValue(alloc,length);
				C.LoadConstant(code,32,16,0); C.Compare(code,32,r,16); C.TrapUnless(code,L.gt,134);
				rt := C.ReadValue(alloc,total);
				C.CheckedMul(code,32,rt,rt,r,16,17);
				C.Unpin(alloc,total); C.Unpin(alloc,length); arg := arg.link
			END;
			IF arg # NIL THEN Error("unsupported NEW dimensions"); RETURN END;
			C.FlushValues(alloc);
			IF descriptor THEN LiteralAddress(E.TypeObj(el),0,0) ELSE C.LoadConstant(code,32,0,tag) END;
			C.Memory(code,TRUE,FALSE,4,1,L.fp,C.ValueHome(alloc,total),16);
			C.LoadConstant(code,32,2,dim); LiteralAddress(E.KNewArr,0,16)
		ELSE Error("unsupported NEW type"); RETURN
		END;
		C.Emit(code,L.BranchReg(TRUE,16));
		value := Make(n.left.typ); r := C.WriteValue(alloc,value);
		C.Move(code,64,r,0); C.Unpin(alloc,value);
		IF total >= 0 THEN C.FreeValue(alloc,total) END;
		IF dim > 0 THEN
			r := C.ReadValue(alloc,value); done := C.NewLabel(code); C.JumpZero(code,64,r,done,FALSE);
			FOR i := 0 TO dim-1 DO
				length := lengths[i]; rd := C.ReadValue(alloc,length);
				C.Memory(code,FALSE,FALSE,4,rd,r,24+4*(dim-1-i),16);
				C.Unpin(alloc,length)
			END;
			C.Bind(code,done); C.Unpin(alloc,value);
			FOR i := 0 TO dim-1 DO C.FreeValue(alloc,lengths[i]) END
		END;
		dst := Address(n.left); IF failed THEN RETURN END;
		r := C.ReadValue(alloc,value); rd := C.ReadValue(alloc,dst);
		C.Memory(code,FALSE,FALSE,8,r,rd,0,16);
		C.Unpin(alloc,dst); C.FreeValue(alloc,dst);
		C.Unpin(alloc,value); C.FreeValue(alloc,value)
	END AllocateObject;

	PROCEDURE ReadStackRegister(n: T.Node);
	(* The AMD64 frontend exposes logical SP=4, FP=5. Only these two
	   architecture-neutral queries are mapped; arbitrary machine registers
	   (and writes to SP, FP or allocator-owned registers) are not supported. *)
		VAR dst,r,reg: INTEGER;
	BEGIN
		IF (n.right.class # nConst) OR (n.left.typ.form # T.Int64) THEN Error("unsupported GETREG query"); RETURN END;
		reg := n.right.conval.intval;
		IF (reg # 4) & (reg # 5) THEN Error("unsupported GETREG register"); RETURN END;
		dst := Address(n.left); IF failed THEN RETURN END;
		r := C.ReadValue(alloc,dst);
		IF reg = 4 THEN C.Emit(code,L.AddSubImm(64,FALSE,FALSE,17,L.sp,0,0))
		ELSE C.Emit(code,L.AddSubImm(64,FALSE,FALSE,17,L.fp,0,0))
		END;
		C.Memory(code,FALSE,FALSE,8,17,r,0,16);
		C.Unpin(alloc,dst); C.FreeValue(alloc,dst)
	END ReadStackRegister;

	PROCEDURE SystemMemory(n: T.Node);
		VAR a,d,ra,rd,v,r: INTEGER; t: T.Struct; item: L.Item;
	BEGIN
		IF n.subcl = getfn THEN
			t := n.left.typ;
			IF ~Scalar(t) THEN Error("unsupported SYSTEM.GET type"); RETURN END;
			a := Expr(n.right); IF failed THEN RETURN END;
			d := Address(n.left); IF failed THEN RETURN END;
			ra := C.ReadValue(alloc,a); rd := C.ReadValue(alloc,d);
			v := Make(t); r := C.WriteValue(alloc,v);
			L.MemoryItem(ra,0,Bytes(t),Floating(t),Signed(t),item); C.LoadItem(code,item,r,16);
			C.Memory(code,FALSE,Floating(t),Bytes(t),r,rd,0,16)
		ELSE
			t := n.right.typ;
			IF ~Scalar(t) THEN Error("unsupported SYSTEM.PUT type"); RETURN END;
			a := Expr(n.left); IF failed THEN RETURN END;
			v := Expr(n.right); IF failed THEN RETURN END;
			ra := C.ReadValue(alloc,a); r := C.ReadValue(alloc,v);
			C.Memory(code,FALSE,Floating(t),Bytes(t),r,ra,0,16)
		END;
		C.Unpin(alloc,a); C.FreeValue(alloc,a);
		C.Unpin(alloc,v); C.FreeValue(alloc,v);
		IF n.subcl = getfn THEN C.Unpin(alloc,d); C.FreeValue(alloc,d) END
	END SystemMemory;


	PROCEDURE DebugMark(pos: INTEGER; name: T.String);
		VAR d: DebugRef;
	BEGIN
		IF objectMode THEN
			NEW(d); d.site := C.Position(code); d.pos := pos; d.name := name;
			IF debugLast = NIL THEN debugFirst := d ELSE debugLast.next := d END;
			debugLast := d
		END
	END DebugMark;

	PROCEDURE DebugProcName(p: T.Object): T.String;
		VAR name: T.Name; receiver: T.Object;

		PROCEDURE Prepend(IN prefix: ARRAY OF SHORTCHAR): BOOLEAN;
			VAR i, size, len: INTEGER;
		BEGIN
			size := LEN(prefix$); len := LEN(name$);
			IF size + 1 + len >= LEN(name) THEN RETURN FALSE END;
			FOR i := len TO 0 BY -1 DO name[size+1+i] := name[i] END;
			name[size] := ".";
			FOR i := 0 TO size-1 DO name[i] := prefix[i] END;
			RETURN TRUE
		END Prepend;

	BEGIN
		IF (p.mnolev = 0) & (p.mode # method) THEN RETURN p.name END;
		name := p.name^$;
		(* Leave the innermost complete names intact if the OCF reader's buffer fills. *)
		WHILE p.mnolev > 0 DO
			p := p.scope.left.link;
			IF ~Prepend(p.name^) THEN RETURN T.NewName(name) END
		END;
		IF p.mode = method THEN
			receiver := p.link.typ.strobj;
			IF (receiver # NIL) & (receiver.name # NIL) THEN
				IF ~Prepend(receiver.name^) THEN RETURN T.NewName(name) END
			END
		END;
		RETURN T.NewName(name)
	END DebugProcName;

	PROCEDURE Statements (n: T.Node; exit: INTEGER);
		VAR a,r,start,done,old,q,d,rd,length: INTEGER; item: L.Item; t: T.Struct;
	BEGIN
		WHILE (n # NIL) & ~failed DO
			IF (n.class # nInitType) & (n.conval # NIL) THEN DebugMark(n.conval.intval,NIL) END;
			CASE n.class OF
			| nInitType: (* Static storage only; no descriptor-dependent operation is enabled. *)
			| nAssign:
				IF n.subcl = T.newfn THEN AllocateObject(n)
				ELSIF ((n.subcl = getfn) OR (n.subcl = putfn)) THEN SystemMemory(n)
				ELSIF n.subcl = getrfn THEN ReadStackRegister(n)
				ELSIF n.subcl = movefn THEN SystemMove(n)
				ELSIF (n.subcl = T.assign) & (StringWidth(n.left) > 0) & (n.right.typ.form IN {T.String8,T.String16}) THEN CopyString(n)
				ELSIF ((n.subcl = T.inclfn) OR (n.subcl = T.exclfn)) THEN
					d := Address(n.left); IF failed THEN RETURN END;
					a := Expr(n.right); IF failed THEN RETURN END;
					r := C.ReadValue(alloc,a); rd := C.ReadValue(alloc,d);
					old := Make(n.left.typ); q := C.WriteValue(alloc,old); SetBit(r,Width(n.right.typ),q);
					C.Memory(code,TRUE,FALSE,4,17,rd,0,16);
					IF n.subcl = T.inclfn THEN C.Emit(code,L.LogicalReg(32,L.orr,FALSE,17,17,q,L.lsl,0))
					ELSE C.Emit(code,L.LogicalReg(32,L.and,TRUE,17,17,q,L.lsl,0))
					END;
					C.Memory(code,FALSE,FALSE,4,17,rd,0,16);
					C.Unpin(alloc,old); C.FreeValue(alloc,old); C.Unpin(alloc,a); C.FreeValue(alloc,a);
					C.Unpin(alloc,d); C.FreeValue(alloc,d)
				ELSE
				IF ~(((n.subcl = T.assign) OR (n.subcl = T.incfn) OR (n.subcl = T.decfn))) THEN Error("unsupported assignment"); RETURN END;
				d := Address(n.left); IF failed THEN RETURN END;
				IF ~Scalar(n.left.typ) THEN
					IF ~Storage(n.left.typ) OR (n.subcl # T.assign) OR (n.left.typ # n.right.typ) THEN Error("unsupported aggregate assignment"); RETURN END;
					IF (n.right.class = nMon) & (n.right.subcl = val) & ByteArray(n.left.typ) THEN
						t := n.right.left.typ;
						IF ~BitScalar(t) OR (Layout(n.left.typ) # Bytes(t)) THEN
							Error("unsupported aggregate SYSTEM.VAL"); RETURN
						END;
						a := Expr(n.right.left); IF failed THEN RETURN END;
						r := C.ReadValue(alloc,a); rd := C.ReadValue(alloc,d);
						C.Memory(code,FALSE,Floating(t),Bytes(t),r,rd,0,16)
					ELSE
						a := Address(n.right); IF failed THEN RETURN END;
						r := C.ReadValue(alloc,a); rd := C.ReadValue(alloc,d);
						Copy(r,rd,Layout(n.left.typ))
					END;
					C.Unpin(alloc,a); C.FreeValue(alloc,a);
					C.Unpin(alloc,d); C.FreeValue(alloc,d)
				ELSE
					t := n.left.typ;
					IF (n.subcl = T.assign) & (t.form = T.Pointer) & t.untagged &
						(StringNode(n.right).class = nConst) & (StringWidth(n.right) > 0) THEN
						IF (t.BaseTyp.comp # openArr) OR
							~(((t.BaseTyp.BaseTyp.form = T.Char8) & (StringWidth(n.right) = 1)) OR
							  ((t.BaseTyp.BaseTyp.form = T.Char16) & (StringWidth(n.right) = 2))) THEN
							Error("unsupported string pointer assignment"); RETURN
						END;
						StringLiteral(StringNode(n.right),a,length); IF failed THEN RETURN END;
						C.FreeValue(alloc,length)
					ELSE a := Expr(n.right)
					END;
					IF failed THEN RETURN END;
					IF n.subcl = T.assign THEN a := WidenFloat(a,n.right.typ,n.left.typ) END;
					r := C.ReadValue(alloc,a); rd := C.ReadValue(alloc,d);
					L.MemoryItem(rd,0,Bytes(n.left.typ),Floating(n.left.typ),Signed(n.left.typ),item);
					IF n.subcl # T.assign THEN
						IF Floating(n.left.typ) THEN Error("unsupported FP increment"); RETURN END;
						old := Make(n.left.typ); q := C.WriteValue(alloc,old);
						C.LoadItem(code,item,q,16);
						IntegerAddSub(Width(n.left.typ),n.subcl = T.decfn,q,q,r);
						Fit(n.left.typ,Width(n.left.typ),q); C.StoreItem(code,item,q,16); C.Unpin(alloc,old); C.FreeValue(alloc,old)
					ELSE ConvertInteger(n.right.typ,n.left.typ,r); C.StoreItem(code,item,r,16)
					END;
					C.Unpin(alloc,d); C.FreeValue(alloc,d);
					C.Unpin(alloc,a); C.FreeValue(alloc,a)
				END END
			| nComp: Statements(n.left,exit); Statements(n.right,exit)
			| nCall: a := Call(n,TRUE)
			| nIf,nWith:
				IF (n.class # nIf) OR (n.subcl # T.assertfn) OR (assertions IN compileOptions) THEN
                    done := C.NewLabel(code); IfParts(n.left,n.right,exit,done,(n.class = nWith) & (n.subcl = 0)); C.Bind(code,done)
                END
			| nCase: CaseStatement(n,exit)
			| nWhile:
				start := C.NewLabel(code); done := C.NewLabel(code); C.Bind(code,start);
				BranchFalse(n.left,done); Statements(n.right,exit); C.Jump(code,start); C.Bind(code,done)
			| nRepeat:
				start := C.NewLabel(code); C.Bind(code,start); Statements(n.left,exit); BranchFalse(n.right,start)
			| nLoop:
				start := C.NewLabel(code); done := C.NewLabel(code); C.Bind(code,start);
				Statements(n.left,done); C.Jump(code,start); C.Bind(code,done)
			| nExit:
				IF exit < 0 THEN Error("EXIT without LOOP") ELSE C.Jump(code,exit) END
			| nReturn:
				IF n.left # NIL THEN
					a := Expr(n.left); IF failed THEN RETURN END;
					a := WidenFloat(a,n.left.typ,n.obj.typ); r := C.ReadValue(alloc,a);
					ConvertInteger(n.left.typ,n.obj.typ,r);
					IF Floating(n.obj.typ) THEN C.Emit(code,L.FloatMove(Width(n.obj.typ),0,r))
					ELSE C.Move(code,Width(n.obj.typ),0,r)
					END;
					C.Unpin(alloc,a); C.FreeValue(alloc,a)
				END;
				C.Jump(code,returnLabel)
			| nTrap: C.Emit(code,L.Trap(n.right.conval.intval))
			ELSE Error("unsupported statement")
			END;
			n := n.link
		END
	END Statements;

	PROCEDURE Scope (o: T.Object);
		VAR size: INTEGER;
	BEGIN
		IF (o = NIL) OR failed THEN RETURN END;
		Scope(o.left);
		IF o.mode IN {var,varPar} THEN
			IF OpenView(o.typ) THEN size := (8+4*(o.typ.n+1)+7) DIV 8*8
			ELSIF RecordParameter(o) THEN size := 16 ELSE size := Layout(o.typ) END;
			IF ~(Storage(o.typ) OR OpenView(o.typ)) OR (size < 0) OR (size > maxLocals-locals) THEN Error("unsupported or oversized local type")
			ELSE o.adr := locals;
				IF OpenView(o.typ) OR RecordParameter(o) THEN INC(locals,size)
				ELSIF o.mode = varPar THEN INC(locals,8)
				ELSE INC(locals,MAX(8,(size+7) DIV 8*8))
				END
			END
		ELSIF ~(o.mode IN {typ,con,localProc,exportedProc}) THEN Error("unsupported local declaration")
		END;
		Scope(o.right)
	END Scope;

	PROCEDURE Register (n: T.Node; VAR main: T.Object);
		VAR p: T.Object; info: Proc;
	BEGIN
		WHILE (n # NIL) & ~failed DO
			IF n.class = nEnter THEN
				p := n.obj;
				IF (p = NIL) OR ~((p.mode IN {localProc,exportedProc}) OR (objectMode & (p.mode = method))) OR (p.mnolev < 0) OR ((p.sysflag # 0) & ~CallbackSignature(p)) OR
					(~Scalar(p.typ) & (p.typ.form # T.NoTyp)) THEN
					IF p # NIL THEN StdLog.String("procedure: "); StdLog.String(LONG(p.name^)); StdLog.Ln END;
					Error("unsupported procedure"); RETURN
				END;
				p.adr := C.NewLabel(code); NEW(info); info.node := n; info.next := procs; procs := info;
				IF (p.mnolev = 0) & (p.name^ = "Main") THEN main := p END;
				Register(n.left,main)
			ELSIF n.class # nInitType THEN Error("unsupported declaration")
			END;
			n := n.link
		END
	END Register;

	PROCEDURE GlobalScope (o: T.Object);
		VAR size,limit: INTEGER;
	BEGIN
		IF o = NIL THEN RETURN END;
		IF objectMode THEN limit:=maxObjectGlobals ELSE limit:=30000 END;
		GlobalScope(o.left);
		IF o.mode = var THEN
			size := Layout(o.typ);
			IF ~Storage(o.typ) OR (size < 0) OR (size > limit-globals-7) THEN Error("unsupported or oversized global type")
			ELSE o.adr := globals; INC(globals,MAX(8,(size+7) DIV 8*8))
			END
		ELSIF ~(o.mode IN {con,typ,localProc,exportedProc}) & ~((o.mode = importedModule) & objectMode) THEN
			StdLog.String("declaration: "); StdLog.String(LONG(o.name^)); StdLog.String(" mode "); StdLog.Int(o.mode); StdLog.Ln;
			Error("unsupported global declaration")
		END;
		GlobalScope(o.right)
	END GlobalScope;

	PROCEDURE AddRoot (offset: INTEGER; ip: BOOLEAN);
	BEGIN
		IF (offset < 0) OR (offset > globals-8) THEN Error("invalid global pointer offset"); RETURN END;
		IF ip THEN
			IF interfaceCount >= maxRoots THEN Error("too many interface roots"); RETURN END;
			interfaceOffsets[interfaceCount] := offset; INC(interfaceCount)
		ELSE
			IF rootCount >= maxRoots THEN Error("too many global roots"); RETURN END;
			rootOffsets[rootCount] := offset; INC(rootCount)
		END
	END AddRoot;

	PROCEDURE FindRoots (t: T.Struct; offset: INTEGER; ip: BOOLEAN);
	(* Same traversal as DevCPE.FindPtrs, including imported private
	   pointer markers. Offsets here are relative to the raw global
	   area, not to Kernel.Module; the OCF writer must add its dsize bias. *)
		VAR f: T.Object; i, before: INTEGER;
	BEGIN
		IF (t = NIL) OR failed THEN RETURN END;
		IF t.form = T.Pointer THEN
			IF ip & (t.sysflag = interface) OR ~ip & ~t.untagged THEN AddRoot(offset,ip) END
		ELSIF (t.comp = rec) & (t.sysflag # union) THEN
			FindRoots(t.BaseTyp,offset,ip); f := t.link;
			WHILE (f # NIL) & (f.mode = field) & ~failed DO
				IF ip & (f.name^ = DevCPM.HdUtPtrName) & (f.sysflag = interface)
					OR ~ip & (f.name^ = DevCPM.HdPtrName) THEN AddRoot(offset+f.adr,ip)
				ELSE FindRoots(f.typ,offset+f.adr,ip)
				END;
				f := f.link
			END
		ELSIF t.comp = arr THEN
			IF t.n > 0 THEN
				before := rootCount + interfaceCount;
				FindRoots(t.BaseTyp,offset,ip);
				IF before # rootCount + interfaceCount THEN
					i := 1;
					WHILE (i < t.n) & ~failed DO
						FindRoots(t.BaseTyp,offset+i*t.BaseTyp.size,ip); INC(i)
					END
				END
			END
		END
	END FindRoots;

	PROCEDURE GlobalRoots (o: T.Object);
	BEGIN
		IF (o = NIL) OR failed THEN RETURN END;
		GlobalRoots(o.left);
		IF o.mode = var THEN FindRoots(o.typ,o.adr,FALSE); FindRoots(o.typ,o.adr,TRUE) END;
		GlobalRoots(o.right)
	END GlobalRoots;

	PROCEDURE BiasGlobals(o: T.Object);
	BEGIN
		IF o # NIL THEN
			BiasGlobals(o.left);
			IF o.mode = var THEN DEC(o.adr,globals) END;
			BiasGlobals(o.right)
		END
	END BiasGlobals;

	PROCEDURE CheckForeignImports(o: T.Object);
	BEGIN
		IF o # NIL THEN
			CheckForeignImports(o.left);
			IF o.used & (o.mode = var) THEN Error("unsupported foreign variable")
			ELSIF o.used & (o.mode = exportedProc) & ~ForeignSignature(o) THEN Error("unsupported foreign signature")
			END;
			CheckForeignImports(o.right)
		END
	END CheckForeignImports;

	PROCEDURE Generate (program: T.Node);
		VAR main,p,f: T.Object; info: Proc; a: C.ArgState; loc: C.ArgLocation; i,r,bytes,k: INTEGER; fp: BOOLEAN;
	BEGIN
		IF ((T.nofGmod # 1) & ~objectMode) OR (T.libName # "") THEN
			Error("unsupported imports or foreign module"); RETURN
		END;
		IF objectMode THEN
			FOR i := 1 TO T.nofGmod-1 DO
				IF T.GlbMod[i].name^ = "$$" THEN
					Error("unsupported COM import"); RETURN
				END
			END
		END;
		globals := 0; GlobalScope(T.topScope.right); IF failed THEN RETURN END;
		rootCount := 0; interfaceCount := 0;
		GlobalRoots(T.topScope.right); IF failed THEN RETURN END;
		IF objectMode THEN BiasGlobals(T.topScope.right) END;
		code := C.New(1048576,131072,131072,65536); procs := NIL; main := NIL; refs := NIL; closeOffset := 0; debugFirst := NIL; debugLast := NIL;
		Register(program.left,main); IF failed THEN RETURN END;
		IF ~objectMode & ((main = NIL) OR (main.mode # exportedProc) OR (main.link # NIL) OR (main.typ.form # T.Int32)) THEN
			Error("expected Main*(): INTEGER"); RETURN
		END;
		info := procs;
		WHILE (info # NIL) & ~failed DO
			locals := 8; Scope(info.node.obj.scope.right); info.localBytes := locals;
			IF locals > maxLocals THEN Error("local storage exceeds standalone frame") END;
			info := info.next
		END;
		IF failed THEN RETURN END;
		level := 0;
		(* Standalone module activation. x28 is preserved by the generated
		   procedures; storage lives until CLOSE completes. *)
		IF ~objectMode & (globals > 30000) THEN Error("global storage exceeds standalone frame"); RETURN END;
		IF objectMode THEN
			C.BeginAllocator(code,8,maxValues,alloc);
			returnLabel := C.NewLabel(code); Statements(program.right,-1); IF failed THEN RETURN END;
			C.Bind(code,returnLabel); C.FinishAllocator(alloc); DebugMark(0,T.NewName("BEGIN"));
			IF program.link # NIL THEN
				closeOffset := C.Position(code);
				C.BeginAllocator(code,8,maxValues,alloc); returnLabel := C.NewLabel(code);
				Statements(program.link,-1); IF failed THEN RETURN END;
				C.Bind(code,returnLabel); C.FinishAllocator(alloc); DebugMark(0,T.NewName("CLOSE"))
			END
		ELSE
		C.BeginAllocator(code,globals+16,maxValues,alloc);
		C.Memory(code,FALSE,FALSE,8,28,L.fp,C.LocalOffset(alloc,globals),16);
		C.LoadConstant(code,64,16,C.LocalOffset(alloc,0));
		C.Emit(code,L.AddExtended(FALSE,FALSE,28,L.fp,16));
		i := 0;
		WHILE i < globals DO C.Memory(code,FALSE,FALSE,8,L.zr,28,i,16); INC(i,8) END;
		returnLabel := C.NewLabel(code); Statements(program.right,-1); IF failed THEN RETURN END;
		C.Bind(code,returnLabel); C.CallLabel(code,main.adr);
		C.Memory(code,FALSE,FALSE,4,0,L.fp,C.LocalOffset(alloc,globals+8),16);
		returnLabel := C.NewLabel(code); Statements(program.link,-1); IF failed THEN RETURN END;
		C.Bind(code,returnLabel);
		C.Memory(code,TRUE,FALSE,4,0,L.fp,C.LocalOffset(alloc,globals+8),16);
		C.Memory(code,TRUE,FALSE,8,28,L.fp,C.LocalOffset(alloc,globals),16);
		C.FinishAllocator(alloc) END; info := procs;
		WHILE (info # NIL) & ~failed DO
			p := info.node.obj; level := p.mnolev+1; locals := info.localBytes;
			info.codeOffset := C.Position(code); C.Bind(code,p.adr); C.BeginAllocator(code,locals,maxValues,alloc);
			IF locals <= 256 THEN
				i := 0;
				WHILE i < locals DO
					C.Memory(code,FALSE,FALSE,8,L.zr,L.fp,C.LocalOffset(alloc,i),16); INC(i,8)
				END
			ELSE
				(* Clear local homes before copying arguments. x16 and x17
				   are scratch registers, not incoming argument registers. *)
				C.LoadConstant(code,64,16,C.LocalOffset(alloc,0));
				C.Emit(code,L.AddExtended(FALSE,FALSE,16,L.fp,16));
				C.LoadConstant(code,64,17,locals DIV 8);
				i := C.NewLabel(code); C.Bind(code,i);
				C.Emit(code,L.LoadStore(FALSE,FALSE,8,L.zr,16,0));
				C.Emit(code,L.AddSubImm(L.w64,FALSE,FALSE,16,16,8,0));
				C.Emit(code,L.AddSubImm(L.w64,TRUE,FALSE,17,17,1,0));
				C.JumpZero(code,L.w64,17,i,TRUE)
			END;
			IF p.mnolev > 0 THEN C.Memory(code,FALSE,FALSE,8,8,L.fp,C.LocalOffset(alloc,0),16) END;
			C.InitArgs(a,TRUE); f := p.link;
			WHILE f # NIL DO
				IF f.mode = varPar THEN
					IF ~(Storage(f.typ) OR OpenView(f.typ)) OR ((f.typ.comp = rec) & ~f.typ.untagged & ~RecordParameter(f)) THEN Error("unsupported VAR parameter"); RETURN END;
					fp := FALSE; bytes := 8
				ELSIF (f.mode = var) & Scalar(f.typ) THEN fp := Floating(f.typ); bytes := Bytes(f.typ)
				ELSIF (f.mode = var) & (Storage(f.typ) OR OpenView(f.typ)) THEN fp := FALSE; bytes := 8
				ELSE Error("unsupported parameter"); RETURN
				END;
				C.PlaceScalar(a,fp,bytes,loc);
				IF loc.kind = C.argStack THEN
					IF fp THEN r := 16 ELSE r := 9 END;
					C.Memory(code,TRUE,fp,bytes,r,L.fp,16+loc.offset,16)
				ELSE r := loc.reg
				END;
				C.Memory(code,FALSE,fp,bytes,r,L.fp,C.LocalOffset(alloc,f.adr),16);
				IF OpenView(f.typ) THEN
					FOR k := 0 TO f.typ.n DO
						C.PlaceScalar(a,FALSE,4,loc);
						IF loc.kind = C.argStack THEN
							r := 9; C.Memory(code,TRUE,FALSE,4,r,L.fp,16+loc.offset,16)
						ELSE r := loc.reg END;
						C.Memory(code,FALSE,FALSE,4,r,L.fp,C.LocalOffset(alloc,f.adr+8+4*k),16)
					END
				ELSIF RecordParameter(f) THEN
					C.PlaceScalar(a,FALSE,8,loc);
					IF loc.kind = C.argStack THEN
						r := 9; C.Memory(code,TRUE,FALSE,8,r,L.fp,16+loc.offset,16)
					ELSE r := loc.reg END;
					C.Memory(code,FALSE,FALSE,8,r,L.fp,C.LocalOffset(alloc,f.adr+8),16)
				END;
				f := f.link
			END;
			(* All incoming registers have been homed before copying values. *)
			f := p.link;
			WHILE f # NIL DO
				IF (f.mode = var) & Storage(f.typ) & ~Scalar(f.typ) THEN
					C.Memory(code,TRUE,FALSE,8,9,L.fp,C.LocalOffset(alloc,f.adr),16);
					C.LoadConstant(code,64,16,C.LocalOffset(alloc,f.adr));
					C.Emit(code,L.AddExtended(FALSE,FALSE,10,L.fp,16));
					C.CopyAggregate(code,9,10,Layout(f.typ),17)
				END;
				f := f.link
			END;
			returnLabel := C.NewLabel(code); Statements(info.node.right,-1);
			IF failed THEN StdLog.String("in procedure "); StdLog.String(LONG(p.name^)); StdLog.Ln; RETURN END;
			IF p.typ.form # T.NoTyp THEN C.Emit(code,L.Trap(131)) END;
			C.Bind(code,returnLabel); C.FinishAllocator(alloc);
			IF objectMode THEN
				DebugMark(0,DebugProcName(p));
				debugLast.scope := p.scope.right;
				debugLast.frameBase := C.LocalOffset(alloc,0)
			END;
			info := info.next
		END;
		IF objectMode THEN
			FOR i := 1 TO T.nofGmod-1 DO
				IF T.GlbMod[i].library # NIL THEN CheckForeignImports(T.GlbMod[i].right) END
			END
		END;
		IF ~failed THEN
			C.Resolve(code);
			IF objectMode THEN
				info := procs;
				WHILE info # NIL DO info.node.obj.adr := info.codeOffset; info := info.next END
			END
		END
	END Generate;

	PROCEDURE OutLocalRefs (o, slot: T.Object; frameBase: INTEGER; packedRefs: BOOLEAN);
	BEGIN
		IF o = NIL THEN RETURN END;
		OutLocalRefs(o.left,slot,frameBase,packedRefs);
		IF (o.mode IN {var,varPar}) &
			((o.typ.form IN {T.Byte .. T.Set,T.Char16,T.Int64,T.ProcTyp}) OR
			(o.typ.form = T.Pointer) & (packedRefs OR (o.typ = T.anyptrtyp) OR (o.typ = T.sysptrtyp) OR o.typ.untagged) OR
			packedRefs & ~o.typ.untagged & ((o.typ.comp = rec) OR
				(o.typ.comp = arr) & (o.typ.BaseTyp.form IN {T.Byte .. T.Set,T.Char16,T.Int64}))) THEN
			(* CPE expects FP-relative offsets. Pass a detached symbol so the
			   original tree retains its allocator offsets. *)
			slot.mode := o.mode; slot.history := o.history; slot.name := o.name;
			slot.typ := o.typ; slot.adr := frameBase+o.adr;
			E.OutRefs(slot)
		END;
		OutLocalRefs(o.right,slot,frameBase,packedRefs)
	END OutLocalRefs;

	PROCEDURE EmitObject;
		VAR i: INTEGER; ref: CodeRef; d: DebugRef; slot: T.Object;
			loader: Kernel.Module; packedRefs: BOOLEAN; options: SET;
	BEGIN
		loader := Kernel.ThisLoadedMod("StdLoader");
		packedRefs := (loader # NIL) & (Kernel.ThisObject(loader,"SupportsPackedDebugRefs") # NIL);
		options := {3,4,6}; IF packedRefs THEN INCL(options,5) END;
		E.Init(processor,options); E.dsize := globals; E.closeLbl := closeOffset;
		DevCPM.NewObj(T.SelfName);
		IF DevCPM.noerr THEN
			E.OutHeader; slot := T.NewObj(); slot.mnolev := 1;
			d := debugFirst;
			FOR i := 0 TO C.Count(code) DO
				WHILE (d # NIL) & (d.site = 4*i) DO
					IF d.name # NIL THEN
						E.OutRefName(d.name^); OutLocalRefs(d.scope,slot,d.frameBase,packedRefs)
					ELSE E.OutSourceRef(d.pos)
					END;
					d := d.next
				END;
				IF i < C.Count(code) THEN E.GenWord(C.WordAt(code,i)) END
			END;
			ASSERT(d = NIL);
			ref := refs;
			WHILE ref # NIL DO E.CodeReference(ref.obj,ref.offset,ref.site); ref := ref.next END;
			E.OutCode
		END;
		IF ~DevCPM.noerr THEN DevCPM.DeleteObj; Error("OCF emission failed") END;
		E.Close
	END EmitObject;

	PROCEDURE Translate (source: TextModels.Model);
		VAR program: T.Node; reader: TextModels.Reader; p: SHORTINT; ext,new: BOOLEAN;
			typeSize: PROCEDURE (typ: T.Struct);
	BEGIN
		reader := source.NewReader(NIL); DevCPM.Init(reader,StdLog.text);
		p := T.processor;
		IF p # lp64Symbols THEN T.processor := lp64Symbols; T.InitDefault END;
		IF oberonMode IN compileOptions THEN INCL(DevCPM.options, DevCPM.oberon) END;
		T.Init(compileOptions); typeSize := DevCPB.typSize; DevCPB.typSize := DevCPLP64.TypeSize;
		DevCPP.Module(program);
		interfaceMode := objectMode & (T.libName # ""); interfaceName := T.SelfName;
		IF DevCPM.noerr THEN
			IF objectMode THEN
				DevCPLP64.Allocate
			END;
			IF DevCPM.noerr THEN
				IF ((T.libName = "") & (objectOutput IN compileOptions)) OR ~objectMode THEN Generate(program) END
			ELSE Error("type allocation failed") END;
			IF objectMode & ~failed THEN
				T.Export(ext,new);
				IF DevCPM.noerr THEN
					IF (T.libName = "") & (objectOutput IN compileOptions) THEN EmitObject END
				ELSE Error("symbol export failed") END;
				(* Even an unchanged interface must be present in the isolated
				   target tree: never depend on the host's symbol file path. *)
				IF ~failed & DevCPM.noerr THEN DevCPM.RegisterNewSym
				ELSE DevCPM.DeleteNewSym END
			END
		ELSE Error("parse or type error")
		END;
		IF ~DevCPM.noerr THEN failed := TRUE END;
		T.Close; IF p # lp64Symbols THEN T.processor := p; T.InitDefault END;
		DevCPB.typSize := typeSize; DevCPM.Close
	END Translate;

	PROCEDURE CompileMode (sourceName: Files.Name; obj: BOOLEAN; opt: SET);
		VAR loc: Files.Locator; f: Files.File; store: Stores.Store;
			target: TextModels.Model; out: TextMappers.Formatter; i,res: INTEGER;
	BEGIN
		failed := FALSE; objectMode := obj; compileOptions := opt;
		loc := Files.dir.This(""); f := Files.dir.Old(loc,sourceName,TRUE);
		IF f = NIL THEN Error("cannot open source"); RETURN END;
		IF f.type = Files.docType THEN Documents.ImportDocument(f,store)
		ELSIF f.type = "cp" THEN StdTextConv.ImportUtf8(f,store)
		ELSE Error("expected .cp or .odc"); RETURN END;
		IF ~(store IS TextViews.View) THEN Error("source is not text"); RETURN END;
		Translate(store(TextViews.View).ThisModel());
		IF ~failed & objectMode THEN
			IF interfaceMode THEN StdLog.String("arm64 interface translation complete "); StdLog.String(LONG(interfaceName))
			ELSE StdLog.String("arm64 OCF translation complete") END; StdLog.Ln
		ELSIF ~failed THEN
			target := TextModels.dir.New(); out.ConnectTo(target);
			out.WriteInt(globals); out.WriteLn;
			out.WriteInt(rootCount); out.WriteLn;
			FOR i := 0 TO rootCount-1 DO out.WriteInt(rootOffsets[i]); out.WriteLn END;
			out.WriteInt(interfaceCount); out.WriteLn;
			FOR i := 0 TO interfaceCount-1 DO out.WriteInt(interfaceOffsets[i]); out.WriteLn END;
			out.ConnectTo(NIL); f := Files.dir.New(loc,Files.dontAsk);
			IF f = NIL THEN Error("cannot create pointer map"); RETURN END;
			StdTextConv.ExportUtf8(TextViews.dir.New(target),f);
			f.Register("Output","roots",Files.dontAsk,res); f.Close;
			IF res # 0 THEN Error("cannot register pointer map"); RETURN END;
			target := TextModels.dir.New(); out.ConnectTo(target);
			FOR i := 0 TO C.Count(code)-1 DO out.WriteInt(C.WordAt(code,i)); out.WriteLn END;
			out.ConnectTo(NIL);
			f := Files.dir.New(loc,Files.dontAsk);
			IF f = NIL THEN Error("cannot create word file"); RETURN END;
			StdTextConv.ExportUtf8(TextViews.dir.New(target),f);
			f.Register("Output","words",Files.dontAsk,res); f.Close;
			IF res # 0 THEN Error("cannot register word file")
			ELSE StdLog.String("arm64 direct translation complete"); StdLog.Ln
			END
		END
	END CompileMode;

	PROCEDURE Compile* (sourceName: Files.Name);
	BEGIN CompileMode(sourceName,FALSE,defaultOptions)
	END Compile;

	PROCEDURE CompileOCF* (sourceName: Files.Name);
	BEGIN CompileMode(sourceName,TRUE,defaultOptions)
	END CompileOCF;
	PROCEDURE CompileOCFChecked* (sourceName: Files.Name): BOOLEAN;
	BEGIN CompileMode(sourceName,TRUE,defaultOptions); RETURN ~failed
	END CompileOCFChecked;
	PROCEDURE CompileOCFOptions* (sourceName: Files.Name; opt: SET): BOOLEAN;
	BEGIN CompileMode(sourceName,TRUE,opt); RETURN ~failed
	END CompileOCFOptions;
END DevCPVarm64.
