MODULE DevCPVarm64;
(** First direct syntax-tree lowering. Uses the existing CP frontend and
    LP64 type model, DevCPCarm64's virtual register allocator, and raw
    AArch64 words. No C generation. OCF emission is a separate stage. *)
	IMPORT T := DevCPT, DevCPM, DevCPB, DevCPP, DevCPVamd64, DevCPE,
		L := DevCPLarm64, C := DevCPCarm64, Files, Documents, Stores,
		StdLog, StdTextConv, TextModels, TextViews, TextMappers;

	CONST
		var = 1; varPar = 2; con = 3; typ = 5; localProc = 6; exportedProc = 7;
		nVar = 0; nConst = 7; nProc = 9; nMon = 11; nDy = 12; nCall = 13;
		nInitType = 14; nEnter = 18; nAssign = 19; nIf = 20; nWhile = 22;
		nRepeat = 23; nLoop = 24; nExit = 25; nReturn = 26; nTrap = 28;
		times = 1; slash = 2; div = 3; mod = 4; and = 5; plus = 6; minus = 7; or = 8;
		eql = 9; neq = 10; lss = 11; leq = 12; gtr = 13; geq = 14; conv = 20;
		odd = 23; not = 33;
		maxArgs = 32; maxValues = 64;

	TYPE
		Proc = POINTER TO RECORD
			node: T.Node; next: Proc
		END;
		Arguments = ARRAY maxArgs OF RECORD id: INTEGER; loc: C.ArgLocation; floating: BOOLEAN END;

	VAR code: C.Code; alloc: C.Allocator; procs: Proc;
		failed: BOOLEAN; locals, returnLabel: INTEGER;

	PROCEDURE Error (IN text: ARRAY OF CHAR);
	BEGIN
		IF ~failed THEN StdLog.String("arm64 direct: "); StdLog.String(text); StdLog.Ln END;
		failed := TRUE
	END Error;

	PROCEDURE Scalar (t: T.Struct): BOOLEAN;
	BEGIN RETURN (t # NIL) & (t.form IN {T.Int32, T.Int64, T.Real32, T.Real64, T.Bool, T.Pointer, T.NilTyp})
	END Scalar;

	PROCEDURE Floating (t: T.Struct): BOOLEAN;
	BEGIN RETURN t.form IN {T.Real32, T.Real64}
	END Floating;

	PROCEDURE Bytes (t: T.Struct): INTEGER;
	BEGIN
		IF t.form = T.Bool THEN RETURN 1
		ELSIF t.form IN {T.Int32, T.Real32} THEN RETURN 4
		ELSE RETURN 8
		END
	END Bytes;

	PROCEDURE Width (t: T.Struct): INTEGER;
	BEGIN RETURN MAX(32, Bytes(t)*8)
	END Width;

	PROCEDURE Make (t: T.Struct): INTEGER;
	BEGIN RETURN C.NewValue(alloc, Bytes(t), Floating(t), (t.form = T.Pointer) & ~t.untagged)
	END Make;

	PROCEDURE Constant (n: T.Node): LONGINT;
		VAR c: T.Const; hi, lo: INTEGER;
	BEGIN
		IF n.typ.form = T.NilTyp THEN RETURN 0 END;
		IF n.obj = NIL THEN c := n.conval ELSE c := n.obj.conval END;
		CASE n.typ.form OF
		| T.Int64: DevCPE.GetLongWords(c, hi, lo); RETURN LONG(hi)*100000000L + LONG(lo) MOD 100000000L
		| T.Real64: DevCPE.GetRealWords(c, hi, lo); RETURN LONG(hi)*100000000L + LONG(lo) MOD 100000000L
		| T.Real32: DevCPE.GetRealWord(c, lo); RETURN LONG(lo) MOD 100000000L
		ELSE RETURN c.intval
		END
	END Constant;

	PROCEDURE Local (n: T.Node): BOOLEAN;
	BEGIN RETURN (n # NIL) & (n.class = nVar) & (n.obj # NIL) &
			(n.obj.mode = var) & (n.obj.mnolev = 1) & Scalar(n.obj.typ)
	END Local;

	PROCEDURE ReadLocal (n: T.Node): INTEGER;
		VAR id, r: INTEGER; item: L.Item;
	BEGIN
		IF ~Local(n) OR (n.typ.form # n.obj.typ.form) THEN Error("unsupported local designator"); RETURN -1 END;
		id := Make(n.typ); r := C.WriteValue(alloc,id);
		L.MemoryItem(L.fp, C.LocalOffset(alloc,n.obj.adr), Bytes(n.typ), Floating(n.typ), TRUE,item);
		C.LoadItem(code,item,r,16); C.Unpin(alloc,id); RETURN id
	END ReadLocal;

	PROCEDURE ^ Expr (n: T.Node): INTEGER;

	PROCEDURE Call (n: T.Node; discard: BOOLEAN): INTEGER;
		VAR p, formal: T.Object; arg: T.Node; a: C.ArgState; list: Arguments;
			i,j,id,r,bytes: INTEGER;
	BEGIN
		IF (n.left = NIL) OR (n.left.class # nProc) THEN Error("direct named calls only"); RETURN -1 END;
		p := n.left.obj;
		IF (p = NIL) OR (p.mnolev # 0) OR ~(p.mode IN {localProc,exportedProc}) OR (p.sysflag # 0) THEN
			Error("unsupported call"); RETURN -1
		END;
		C.InitArgs(a,TRUE); i := 0; arg := n.right; formal := p.link;
		WHILE (arg # NIL) & ~failed DO
			IF (i >= maxArgs) OR (formal = NIL) OR (formal.mode # var) OR
				~Scalar(formal.typ) OR ((formal.typ.form # arg.typ.form) & ~((formal.typ.form = T.Pointer) & (arg.typ.form = T.NilTyp))) THEN
				Error("unsupported parameter"); RETURN -1
			END;
			id := Expr(arg); IF failed THEN RETURN -1 END;
			list[i].id := id; list[i].floating := Floating(formal.typ);
			C.PlaceScalar(a,list[i].floating,Bytes(formal.typ),list[i].loc);
			INC(i); arg := arg.link; formal := formal.link
		END;
		IF formal # NIL THEN Error("missing parameter"); RETURN -1 END;
		C.FlushValues(alloc); bytes := C.StackArgBytes(a); C.AdjustSP(code,TRUE,bytes);
		FOR j := 0 TO i-1 DO
			id := list[j].id; r := C.ReadValue(alloc,id);
			C.PassScalar(code,list[j].loc,list[j].floating,TRUE,r,16);
			C.Unpin(alloc,id)
		END;
		C.CallLabel(code,p.adr); C.AdjustSP(code,FALSE,bytes);
		(* Homes of pointer arguments stay live throughout the call. *)
		FOR j := 0 TO i-1 DO C.FreeValue(alloc,list[j].id) END;
		IF discard THEN RETURN -1 END;
		IF ~Scalar(n.typ) THEN Error("unsupported result"); RETURN -1 END;
		id := Make(n.typ); r := C.WriteValue(alloc,id);
		IF Floating(n.typ) THEN C.Emit(code,L.FloatMove(Width(n.typ),r,0))
		ELSE C.Move(code,Width(n.typ),r,0)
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

	PROCEDURE Dyadic (n: T.Node): INTEGER;
		VAR a,b,d,r1,r2,rd,extra,re,w,cond,done: INTEGER; fp: BOOLEAN;
	BEGIN
		a := Expr(n.left); IF failed THEN RETURN -1 END;
		IF n.subcl IN {and,or} THEN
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
		IF (n.left.typ.form # n.right.typ.form) &
			~((n.left.typ.form IN {T.Pointer,T.NilTyp}) & (n.right.typ.form IN {T.Pointer,T.NilTyp})) THEN
			Error("mixed operand types"); RETURN -1
		END;
		IF (n.left.typ.form IN {T.Pointer,T.NilTyp}) & ~(n.subcl IN {eql,neq}) THEN
			Error("unsupported pointer operator"); RETURN -1
		END;
		fp := Floating(n.left.typ); w := Width(n.left.typ);
		r1 := C.ReadValue(alloc,a); r2 := C.ReadValue(alloc,b);
		d := Make(n.typ); rd := C.WriteValue(alloc,d);
		IF n.subcl IN {eql,neq,lss,leq,gtr,geq} THEN
			cond := Condition(n.subcl,fp);
			IF fp THEN C.Emit(code,L.FloatCompare(w,r1,r2)) ELSE C.Compare(code,w,r1,r2) END;
			C.LoadConstant(code,32,16,1); C.Emit(code,L.Select(32,rd,16,L.zr,cond))
		ELSIF fp THEN
			CASE n.subcl OF
			| plus: C.Emit(code,L.FloatBinary(w,L.fadd,rd,r1,r2))
			| minus: C.Emit(code,L.FloatBinary(w,L.fsub,rd,r1,r2))
			| times: C.Emit(code,L.FloatBinary(w,L.fmul,rd,r1,r2))
			| slash: C.Emit(code,L.FloatBinary(w,L.fdiv,rd,r1,r2))
			ELSE Error("unsupported floating operator")
			END
		ELSE
			CASE n.subcl OF
			| plus,minus: C.CheckedAddSub(code,w,n.subcl = minus,rd,r1,r2)
			| times: C.CheckedMul(code,w,rd,r1,r2,16,17)
			| div,mod:
				extra := Make(n.typ); re := C.WriteValue(alloc,extra);
				IF n.subcl = div THEN C.DivideFloor(code,w,rd,re,r1,r2,16)
				ELSE C.DivideFloor(code,w,re,rd,r1,r2,16)
				END;
				C.Unpin(alloc,extra); C.FreeValue(alloc,extra)
			ELSE Error("unsupported integer operator")
			END
		END;
		C.Unpin(alloc,a); C.Unpin(alloc,b); C.Unpin(alloc,d);
		C.FreeValue(alloc,a); C.FreeValue(alloc,b); RETURN d
	END Dyadic;

	PROCEDURE Expr (n: T.Node): INTEGER;
		VAR id,r,a,ra,w,tmp,bound,rt,rb: INTEGER; item: L.Item; t: T.Struct;
	BEGIN
		IF failed THEN RETURN -1 END;
		IF (n = NIL) OR ~Scalar(n.typ) THEN Error("unsupported expression type"); RETURN -1 END;
		t := n.typ; w := Width(t);
		CASE n.class OF
		| nConst:
			id := Make(t); r := C.WriteValue(alloc,id);
			L.Constant(Constant(n),Bytes(t),Floating(t),TRUE,item);
			C.LoadItem(code,item,r,16); C.Unpin(alloc,id); RETURN id
		| nVar: RETURN ReadLocal(n)
		| nDy: RETURN Dyadic(n)
		| nCall: RETURN Call(n,FALSE)
		| nMon:
			a := Expr(n.left); IF failed THEN RETURN -1 END;
			ra := C.ReadValue(alloc,a); id := Make(t); r := C.WriteValue(alloc,id);
			CASE n.subcl OF
			| minus:
				IF Floating(t) THEN Error("floating negation not yet lowered")
				ELSE C.LoadConstant(code,w,16,0); C.CheckedAddSub(code,w,TRUE,r,16,ra)
				END
			| not,odd:
				C.LoadConstant(code,32,16,1);
				IF n.subcl = not THEN C.Emit(code,L.LogicalReg(32,L.eor,FALSE,r,ra,16,L.lsl,0))
				ELSE C.Emit(code,L.LogicalReg(32,L.and,FALSE,r,ra,16,L.lsl,0))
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
					C.Unpin(alloc,tmp); C.Unpin(alloc,bound);
					C.FreeValue(alloc,tmp); C.FreeValue(alloc,bound)
				ELSIF (w = 64) & (Width(n.left.typ) = 32) THEN C.Emit(code,L.SignExtend(64,32,r,ra))
				ELSIF (w = 32) & (Width(n.left.typ) = 64) THEN
					C.CheckNarrow(code,64,32,ra,16,TRUE); C.Move(code,32,r,ra)
				ELSE C.Move(code,w,r,ra)
				END
			ELSE Error("unsupported unary operator")
			END;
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

	PROCEDURE ^ Statements (n: T.Node; exit: INTEGER);

	PROCEDURE IfParts (b,other: T.Node; exit,done: INTEGER);
		VAR next: INTEGER;
	BEGIN
		WHILE (b # NIL) & ~failed DO
			next := C.NewLabel(code); BranchFalse(b.left,next);
			Statements(b.right,exit); C.Jump(code,done); C.Bind(code,next); b := b.link
		END;
		Statements(other,exit)
	END IfParts;

	PROCEDURE Statements (n: T.Node; exit: INTEGER);
		VAR a,r,start,done,old,q: INTEGER; item: L.Item;
	BEGIN
		WHILE (n # NIL) & ~failed DO
			CASE n.class OF
			| nAssign:
				IF ~Local(n.left) OR ~(n.subcl IN {T.assign,T.incfn,T.decfn}) THEN Error("unsupported assignment"); RETURN END;
				a := Expr(n.right); IF failed THEN RETURN END;
				r := C.ReadValue(alloc,a);
				L.MemoryItem(L.fp,C.LocalOffset(alloc,n.left.obj.adr),Bytes(n.left.typ),Floating(n.left.typ),TRUE,item);
				IF n.subcl # T.assign THEN
					IF Floating(n.left.typ) THEN Error("unsupported FP increment"); RETURN END;
					old := Make(n.left.typ); q := C.WriteValue(alloc,old);
					C.LoadItem(code,item,q,16);
					C.CheckedAddSub(code,Width(n.left.typ),n.subcl = T.decfn,q,q,r);
					C.StoreItem(code,item,q,16); C.Unpin(alloc,old); C.FreeValue(alloc,old)
				ELSE C.StoreItem(code,item,r,16)
				END;
				C.Unpin(alloc,a); C.FreeValue(alloc,a)
			| nCall: a := Call(n,TRUE)
			| nIf:
				done := C.NewLabel(code); IfParts(n.left,n.right,exit,done); C.Bind(code,done)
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
					r := C.ReadValue(alloc,a);
					IF Floating(n.left.typ) THEN C.Emit(code,L.FloatMove(Width(n.left.typ),0,r))
					ELSE C.Move(code,Width(n.left.typ),0,r)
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
	BEGIN
		IF (o = NIL) OR failed THEN RETURN END;
		Scope(o.left);
		IF o.mode = var THEN
			IF ~Scalar(o.typ) THEN Error("unsupported local type")
			ELSE o.adr := locals; INC(locals,8)
			END
		ELSIF ~(o.mode IN {typ,con}) THEN Error("unsupported local declaration")
		END;
		Scope(o.right)
	END Scope;

	PROCEDURE Register (n: T.Node; VAR main: T.Object);
		VAR p: T.Object; info: Proc;
	BEGIN
		WHILE (n # NIL) & ~failed DO
			IF n.class = nEnter THEN
				p := n.obj;
				IF (p = NIL) OR ~(p.mode IN {localProc,exportedProc}) OR (p.mnolev # 0) OR (p.sysflag # 0) OR
					(~Scalar(p.typ) & (p.typ.form # T.NoTyp)) OR (n.left # NIL) THEN
					Error("unsupported procedure"); RETURN
				END;
				p.adr := C.NewLabel(code); NEW(info); info.node := n; info.next := procs; procs := info;
				IF p.name^ = "Main" THEN main := p END
			ELSE Error("unsupported declaration")
			END;
			n := n.link
		END
	END Register;

	PROCEDURE GlobalScope (o: T.Object);
	BEGIN
		IF o = NIL THEN RETURN END;
		GlobalScope(o.left);
		IF ~(o.mode IN {con,typ,localProc,exportedProc}) THEN Error("unsupported global declaration") END;
		GlobalScope(o.right)
	END GlobalScope;

	PROCEDURE Generate (program: T.Node);
		VAR main,p,f: T.Object; info: Proc; a: C.ArgState; loc: C.ArgLocation; i,r: INTEGER;
	BEGIN
		IF (T.nofGmod # 1) OR (T.libName # "") OR (program.right # NIL) OR (program.link # NIL) THEN
			Error("imports and module initialization/termination not yet lowered"); RETURN
		END;
		GlobalScope(T.topScope.right); IF failed THEN RETURN END;
		code := C.New(65536,4096,4096,128); procs := NIL; main := NIL;
		Register(program.left,main); IF failed THEN RETURN END;
		IF (main = NIL) OR (main.mode # exportedProc) OR (main.link # NIL) OR (main.typ.form # T.Int32) THEN
			Error("expected Main*(): INTEGER"); RETURN
		END;
		C.Jump(code,main.adr); info := procs;
		WHILE (info # NIL) & ~failed DO
			p := info.node.obj; locals := 0; Scope(p.scope.right); IF failed THEN RETURN END;
			C.Bind(code,p.adr); C.BeginAllocator(code,locals,maxValues,alloc);
			i := 0;
			WHILE i < locals DO
				C.Memory(code,FALSE,FALSE,8,L.zr,L.fp,C.LocalOffset(alloc,i),16); INC(i,8)
			END;
			C.InitArgs(a,TRUE); f := p.link;
			WHILE f # NIL DO
				IF (f.mode # var) OR ~Scalar(f.typ) THEN Error("unsupported parameter"); RETURN END;
				C.PlaceScalar(a,Floating(f.typ),Bytes(f.typ),loc);
				IF loc.kind = C.argStack THEN
					IF Floating(f.typ) THEN r := 16 ELSE r := 9 END;
					C.Memory(code,TRUE,Floating(f.typ),Bytes(f.typ),r,L.fp,16+loc.offset,16)
				ELSE r := loc.reg
				END;
				C.Memory(code,FALSE,Floating(f.typ),Bytes(f.typ),r,L.fp,C.LocalOffset(alloc,f.adr),16);
				f := f.link
			END;
			returnLabel := C.NewLabel(code); Statements(info.node.right,-1);
			IF failed THEN RETURN END;
			IF p.typ.form # T.NoTyp THEN C.Emit(code,L.Trap(131)) END;
			C.Bind(code,returnLabel); C.FinishAllocator(alloc); info := info.next
		END;
		IF ~failed THEN C.Resolve(code) END
	END Generate;

	PROCEDURE Translate (source: TextModels.Model);
		VAR program: T.Node; reader: TextModels.Reader; p: SHORTINT;
			typeSize: PROCEDURE (typ: T.Struct);
	BEGIN
		reader := source.NewReader(NIL); DevCPM.Init(reader,StdLog.text);
		p := T.processor;
		IF p # DevCPVamd64.processor THEN T.processor := DevCPVamd64.processor; T.InitDefault END;
		T.Init({2}); typeSize := DevCPB.typSize; DevCPB.typSize := DevCPVamd64.TypeSize;
		DevCPP.Module(program);
		IF DevCPM.noerr THEN Generate(program) ELSE Error("parse or type error") END;
		T.Close; IF p # DevCPVamd64.processor THEN T.processor := p; T.InitDefault END;
		DevCPB.typSize := typeSize; DevCPM.Close
	END Translate;

	PROCEDURE Compile* (sourceName: Files.Name);
		VAR loc: Files.Locator; f: Files.File; store: Stores.Store;
			target: TextModels.Model; out: TextMappers.Formatter; i,res: INTEGER;
	BEGIN
		failed := FALSE;
		loc := Files.dir.This(""); f := Files.dir.Old(loc,sourceName,TRUE);
		IF f = NIL THEN Error("cannot open source"); RETURN END;
		IF f.type = Files.docType THEN Documents.ImportDocument(f,store)
		ELSIF f.type = "cp" THEN StdTextConv.ImportUtf8(f,store)
		ELSE Error("expected .cp or .odc"); RETURN END;
		IF ~(store IS TextViews.View) THEN Error("source is not text"); RETURN END;
		Translate(store(TextViews.View).ThisModel());
		IF ~failed THEN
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
	END Compile;
END DevCPVarm64.
