MODULE DevArm64C;
(** Cross compiler for standalone scalar Component Pascal programs.
    License: The 2-Clause BSD License (see LICENSE.txt). *)

	IMPORT DevCPM, T := DevCPT, DevCPB, DevCPP, DevCPVamd64, DevCPE,
		Files, Documents, Stores, StdLog, StdTextConv, TextModels, TextViews, TextMappers;

	CONST
		(* Frontend object modes and node classes, documented in DevCPT. *)
		var = 1; varPar = 2; con = 3; typ = 5; localProc = 6; exportedProc = 7;
		nVar = 0; nVarPar = 1; nConst = 7; nProc = 9; nMon = 11; nDy = 12; nCall = 13;
		nAssign = 19; nIf = 20; nWhile = 22; nRepeat = 23; nLoop = 24;
		nExit = 25; nReturn = 26; nTrap = 28;
		(* Operators from DevCPB. *)
		times = 1; div = 3; mod = 4; and = 5; plus = 6; minus = 7; or = 8;
		eql = 9; neq = 10; lss = 11; leq = 12; gtr = 13; geq = 14;
		conv = 20; abs = 21; odd = 23; not = 33;

	TYPE Args = ARRAY 32 OF INTEGER;

	VAR out: TextMappers.Formatter; nextId, indentation: INTEGER;
		failed: BOOLEAN;

	PROCEDURE Error (IN message: ARRAY OF CHAR);
	BEGIN
		IF ~failed THEN
			StdLog.String("arm64 C backend: "); StdLog.String(message); StdLog.Ln
		END;
		failed := TRUE
	END Error;

	PROCEDURE Put (IN s: ARRAY OF CHAR);
	BEGIN out.WriteString(s)
	END Put;

	PROCEDURE Number (n: LONGINT);
	BEGIN out.WriteInt(n)
	END Number;

	PROCEDURE Indent;
		VAR i: INTEGER;
	BEGIN FOR i := 1 TO indentation DO Put("    ") END
	END Indent;

	PROCEDURE Line (IN s: ARRAY OF CHAR);
	BEGIN Indent; Put(s); out.WriteLn
	END Line;

	PROCEDURE Open (IN s: ARRAY OF CHAR);
	BEGIN Line(s); INC(indentation)
	END Open;

	PROCEDURE End;
	BEGIN DEC(indentation); Line("}")
	END End;

	PROCEDURE Fresh (): INTEGER;
	BEGIN INC(nextId); RETURN nextId
	END Fresh;

	PROCEDURE Name (IN prefix: ARRAY OF CHAR; id: INTEGER);
	BEGIN Put(prefix); Number(id)
	END Name;

	PROCEDURE Scalar (t: T.Struct): BOOLEAN;
	BEGIN RETURN (t # NIL) & (t.form IN {T.Byte, T.Bool, T.Int8, T.Int16, T.Int32, T.Int64})
	END Scalar;

	PROCEDURE CType (t: T.Struct);
	BEGIN
		CASE t.form OF
		| T.Byte, T.Int8: Put("signed char")
		| T.Int16: Put("short")
		| T.Bool, T.Int32: Put("int")
		| T.Int64: Put("long long")
		| T.NoTyp: Put("void")
		ELSE Error("unsupported scalar type")
		END
	END CType;

	PROCEDURE Temp (id: INTEGER);
	BEGIN Name("t", id)
	END Temp;

	PROCEDURE TempDecl (id: INTEGER);
	BEGIN Indent; Put("long long "); Temp(id); Put(" = ")
	END TempDecl;

	PROCEDURE EndStatement;
	BEGIN Put(";"); out.WriteLn
	END EndStatement;

	PROCEDURE Narrow (t: T.Struct; id: INTEGER);
	BEGIN
		IF t.form IN {T.Byte, T.Int8, T.Int16, T.Int32} THEN
			Put("cp_narrow("); Temp(id); Put(", ");
			CASE t.form OF
			| T.Byte, T.Int8: Put("8")
			| T.Int16: Put("16")
			| T.Int32: Put("32")
			END;
			Put(")")
		ELSE Temp(id)
		END
	END Narrow;

	PROCEDURE ParamOf (p, o: T.Object): BOOLEAN;
	BEGIN
		IF p = NIL THEN RETURN FALSE END;
		p := p.link;
		WHILE (p # NIL) & (p # o) DO p := p.link END;
		RETURN p # NIL
	END ParamOf;

	PROCEDURE Scope (o, p: T.Object; declare: BOOLEAN);
	BEGIN
		IF (o = NIL) OR failed THEN RETURN END;
		Scope(o.left, p, declare);
		CASE o.mode OF
		| var, varPar:
			IF ~Scalar(o.typ) THEN Error("only scalar variable and parameter types are supported")
			ELSIF ~declare THEN o.adr := Fresh()
			ELSIF ~ParamOf(p, o) THEN
				Indent;
				IF p = NIL THEN Put("static ") END;
				CType(o.typ); Put(" "); Name("v", o.adr); Put(" = 0"); EndStatement
			END
		| con, typ, localProc, exportedProc:
		ELSE Error("unsupported declaration")
		END;
		Scope(o.right, p, declare)
	END Scope;

	PROCEDURE Designator (n: T.Node): BOOLEAN;
	BEGIN
		RETURN (n # NIL) & (n.class IN {nVar, nVarPar}) &
			(n.obj # NIL) & (n.obj.mnolev >= 0) & Scalar(n.typ)
	END Designator;

	PROCEDURE Design (n: T.Node; address: BOOLEAN);
	BEGIN
		IF ~Designator(n) THEN Error("expected a scalar variable"); RETURN END;
		IF n.obj.mode = varPar THEN
			IF ~address THEN Put("*") END
		ELSIF address THEN Put("&")
		END;
		Name("v", n.obj.adr)
	END Design;

	PROCEDURE ^ Expr (n: T.Node): INTEGER;

	PROCEDURE Call (n: T.Node; id: INTEGER);
		VAR p, f: T.Object; a: T.Node; values: Args; i: INTEGER;
	BEGIN
		IF (n.left = NIL) OR (n.left.class # nProc) THEN Error("only direct calls are supported"); RETURN END;
		p := n.left.obj;
		IF (p = NIL) OR (p.mnolev # 0) OR ~(p.mode IN {localProc, exportedProc}) THEN
			Error("expected a procedure in this module"); RETURN
		END;
		i := 0; f := p.link; a := n.right;
		WHILE a # NIL DO
			IF (i = LEN(values)) OR (f = NIL) THEN Error("unsupported argument list"); RETURN END;
			IF f.mode = varPar THEN
				IF ~Designator(a) THEN Error("only scalar variables may be passed by reference"); RETURN END
			ELSE values[i] := Expr(a)
			END;
			INC(i); f := f.link; a := a.link
		END;
		IF id = 0 THEN Indent ELSE TempDecl(id) END;
		Name("p", p.adr); Put("(");
		i := 0; f := p.link; a := n.right;
		WHILE a # NIL DO
			IF i # 0 THEN Put(", ") END;
			IF f.mode = varPar THEN Design(a, TRUE) ELSE Narrow(f.typ, values[i]) END;
			INC(i); f := f.link; a := a.link
		END;
		Put(")"); EndStatement
	END Call;

	PROCEDURE Const (n: T.Node);
		VAR c: T.Const; high, low: INTEGER;
	BEGIN
		IF n.obj = NIL THEN c := n.conval ELSE c := n.obj.conval END;
		IF n.typ.form = T.Int64 THEN
			DevCPE.GetLongWords(c, high, low);
			Put("(long long)(((unsigned long long)");
			Number(LONG(high) MOD 100000000L); Put(" << 32) | ");
			Number(LONG(low) MOD 100000000L); Put("ull)")
		ELSE Number(c.intval)
		END
	END Const;

	PROCEDURE Dyadic (n: T.Node; id: INTEGER);
		VAR l, r: INTEGER; op: ARRAY 8 OF CHAR; fn: ARRAY 12 OF CHAR;
	BEGIN
		l := Expr(n.left);
		IF n.subcl IN {and, or} THEN
			TempDecl(id); Temp(l); EndStatement;
			Indent; Put("if (");
			IF n.subcl = or THEN Put("!") END;
			Temp(id); Put(") {"); out.WriteLn; INC(indentation);
			r := Expr(n.right);
			Indent; Temp(id); Put(" = "); Temp(r); EndStatement; End;
			RETURN
		END;
		r := Expr(n.right); TempDecl(id);
		CASE n.subcl OF
		| plus: fn := "cp_add"
		| minus: fn := "cp_sub"
		| times: fn := "cp_mul"
		| div: fn := "cp_div"
		| mod: fn := "cp_mod"
		| eql: op := " == "
		| neq: op := " != "
		| lss: op := " < "
		| leq: op := " <= "
		| gtr: op := " > "
		| geq: op := " >= "
		ELSE Error("unsupported binary operator"); RETURN
		END;
		IF n.subcl IN {plus, minus, times, div, mod} THEN
			Put(fn); Put("("); Temp(l); Put(", "); Temp(r); Put(")")
		ELSE Temp(l); Put(op); Temp(r)
		END;
		EndStatement
	END Dyadic;

	PROCEDURE Expr (n: T.Node): INTEGER;
		VAR id, value: INTEGER;
	BEGIN
		IF failed THEN RETURN 0 END;
		IF (n = NIL) OR ~Scalar(n.typ) THEN Error("unsupported expression type"); RETURN 0 END;
		id := Fresh();
		CASE n.class OF
		| nConst: TempDecl(id); Const(n); EndStatement
		| nVar, nVarPar: TempDecl(id); Design(n, FALSE); EndStatement
		| nCall: Call(n, id)
		| nDy: Dyadic(n, id)
		| nMon:
			value := Expr(n.left);
			TempDecl(id);
			CASE n.subcl OF
			| minus: Put("cp_sub(0, "); Temp(value); Put(")")
			| abs: Put("cp_abs("); Temp(value); Put(")")
			| odd: Put("1 & "); Temp(value)
			| not: Put("!"); Temp(value)
			| conv: Narrow(n.typ, value)
			ELSE Error("unsupported unary operator")
			END;
			EndStatement
		ELSE Error("unsupported expression")
		END;
		IF (n.class = nDy) OR ((n.class = nMon) & (n.subcl # conv)) THEN
			IF n.typ.form IN {T.Byte, T.Int8, T.Int16, T.Int32} THEN
				Indent; Temp(id); Put(" = "); Narrow(n.typ, id); EndStatement
			END
		END;
		RETURN id
	END Expr;

	PROCEDURE ^ Statements (n: T.Node; exit: INTEGER);

	PROCEDURE IfParts (branch, otherwise: T.Node; exit: INTEGER);
		VAR value: INTEGER;
	BEGIN
		IF branch = NIL THEN Statements(otherwise, exit)
		ELSE
			value := Expr(branch.left);
			Indent; Put("if ("); Temp(value); Put(") {"); out.WriteLn; INC(indentation);
			Statements(branch.right, exit); End;
			IF (branch.link # NIL) OR (otherwise # NIL) THEN
				Open("else {"); IfParts(branch.link, otherwise, exit); End
			END
		END
	END IfParts;

	PROCEDURE Condition (n: T.Node; negate: BOOLEAN);
		VAR value: INTEGER;
	BEGIN
		value := Expr(n);
		Indent; Put("if (");
		IF negate THEN Put("!") END;
		Temp(value); Put(") break"); EndStatement
	END Condition;

	PROCEDURE Statements (n: T.Node; exit: INTEGER);
		VAR value, label: INTEGER;
	BEGIN
		WHILE (n # NIL) & ~failed DO
			CASE n.class OF
			| nAssign:
				IF n.subcl IN {T.assign, T.incfn, T.decfn} THEN
					value := Expr(n.right);
					IF n.subcl # T.assign THEN
						label := Fresh(); TempDecl(label);
						IF n.subcl = T.incfn THEN Put("cp_add(") ELSE Put("cp_sub(") END;
						Design(n.left, FALSE); Put(", "); Temp(value); Put(")"); EndStatement;
						value := label
					END;
					Indent; Design(n.left, FALSE); Put(" = "); Narrow(n.left.typ, value); EndStatement
				ELSE Error("unsupported assignment")
				END
			| nCall: Call(n, 0)
			| nIf: IfParts(n.left, n.right, exit)
			| nWhile:
				Open("for (;;) {"); Condition(n.left, TRUE); Statements(n.right, exit); End
			| nRepeat:
				Open("for (;;) {"); Statements(n.left, exit); Condition(n.right, FALSE); End
			| nLoop:
				label := Fresh(); Open("for (;;) {"); Statements(n.left, label); End;
				Indent; Name("out", label); Put(": ;"); out.WriteLn
			| nExit:
				IF exit = 0 THEN Error("EXIT outside LOOP")
				ELSE Indent; Put("goto "); Name("out", exit); EndStatement
				END
			| nReturn:
				IF n.left = NIL THEN Line("return;")
				ELSE
					value := Expr(n.left);
					Indent; Put("return "); Narrow(n.obj.typ, value); EndStatement
				END
			| nTrap: Line("__builtin_trap();")
			ELSE Error("unsupported statement")
			END;
			n := n.link
		END
	END Statements;

	PROCEDURE Signature (p: T.Object);
		VAR f: T.Object;
	BEGIN
		CType(p.typ); Put(" "); Name("p", p.adr); Put("(");
		f := p.link;
		IF f = NIL THEN Put("void") END;
		WHILE f # NIL DO
			CType(f.typ); Put(" ");
			IF f.mode = varPar THEN Put("*") END;
			Name("v", f.adr); f := f.link;
			IF f # NIL THEN Put(", ") END
		END;
		Put(")")
	END Signature;

	PROCEDURE Runtime;
	BEGIN
		Line("/* Generated by the BBCP standalone ARM64 C backend. */");
		Line('_Static_assert(__CHAR_BIT__ == 8 && sizeof(short) == 2, "short integer widths");');
		Line('_Static_assert(sizeof(int) == 4 && sizeof(long long) == 8, "integer widths");');
		Line("#define CP_INLINE static inline __attribute__((unused))");
		Line("CP_INLINE long long cp_add(long long a, long long b) {");
		Line("    long long r;");
		Line("    if (__builtin_add_overflow(a, b, &r)) __builtin_trap();");
		Line("    return r;");
		Line("}");
		Line("CP_INLINE long long cp_sub(long long a, long long b) {");
		Line("    long long r;");
		Line("    if (__builtin_sub_overflow(a, b, &r)) __builtin_trap();");
		Line("    return r;");
		Line("}");
		Line("CP_INLINE long long cp_mul(long long a, long long b) {");
		Line("    long long r;");
		Line("    if (__builtin_mul_overflow(a, b, &r)) __builtin_trap();");
		Line("    return r;");
		Line("}");
		Line("CP_INLINE long long cp_abs(long long a) { return a < 0 ? cp_sub(0, a) : a; }");
		Line("CP_INLINE void cp_check_divisor(long long a, long long b) {");
		Line("    if (!b || (a == -__LONG_LONG_MAX__ - 1 && b == -1)) __builtin_trap();");
		Line("}");
		Line("CP_INLINE long long cp_div(long long a, long long b) {");
		Line("    cp_check_divisor(a, b);");
		Line("    long long r = a % b;");
		Line("    return a / b - (r != 0 && (r < 0) != (b < 0));");
		Line("}");
		Line("CP_INLINE long long cp_mod(long long a, long long b) {");
		Line("    cp_check_divisor(a, b);");
		Line("    long long r = a % b;");
		Line("    return r != 0 && (r < 0) != (b < 0) ? r + b : r;");
		Line("}");
		Line("CP_INLINE long long cp_narrow(long long a, int bits) {");
		Line("    long long bound = 1ll << (bits - 1);");
		Line("    if (a < -bound || a >= bound) __builtin_trap();");
		Line("    return a;");
		Line("}");
		out.WriteLn
	END Runtime;

	PROCEDURE Generate (program: T.Node);
		VAR n: T.Node; entry, p: T.Object;
	BEGIN
		IF (T.nofGmod # 1) OR T.SYSimported OR (T.libName # "") THEN
			Error("imports, SYSTEM, and external modules are unsupported"); RETURN
		END;
		Scope(T.topScope.right, NIL, FALSE);
		entry := NIL; n := program.left;
		WHILE (n # NIL) & ~failed DO
			p := n.obj;
			IF (p = NIL) OR ~(p.mode IN {localProc, exportedProc}) OR (p.sysflag # 0) OR (n.left # NIL) THEN
				Error("expected a module-level procedure with the default calling convention")
			ELSIF (p.typ.form # T.NoTyp) & ~Scalar(p.typ) THEN Error("unsupported result type")
			ELSE
				p.adr := Fresh(); Scope(p.scope.right, p, FALSE);
				IF p.name^ = "Main" THEN entry := p END
			END;
			n := n.link
		END;
		IF failed THEN RETURN END;
		IF (entry = NIL) OR (entry.mode # exportedProc) OR (entry.link # NIL) OR (entry.typ.form # T.Int32) THEN
			Error("expected PROCEDURE Main* (): INTEGER"); RETURN
		END;

		Runtime; Scope(T.topScope.right, NIL, TRUE);
		n := program.left;
		WHILE (n # NIL) & ~failed DO
			Signature(n.obj); EndStatement; n := n.link
		END;
		n := program.left;
		WHILE (n # NIL) & ~failed DO
			out.WriteLn; p := n.obj;
			Signature(p); Put(" {"); out.WriteLn; INC(indentation);
			Scope(p.scope.right, p, TRUE); Statements(n.right, 0);
			IF p.typ.form # T.NoTyp THEN Line("__builtin_trap();") END;
			End; n := n.link
		END;
		Open("static void cp_init(void) {"); Statements(program.right, 0); End;
		Open("static void cp_close(void) {"); Statements(program.link, 0); End;
		Open("int main(void) {"); Line("cp_init();");
		Indent; Put("int status = "); Name("p", entry.adr); Put("()"); EndStatement;
		Line("cp_close();"); Line("return status;"); End
	END Generate;

	PROCEDURE Translate (source, target: TextModels.Model);
		VAR program: T.Node; reader: TextModels.Reader; p: SHORTINT;
			typeSize: PROCEDURE (typ: T.Struct);
	BEGIN
		reader := source.NewReader(NIL);
		DevCPM.Init(reader, StdLog.text);
		(* Reuse the frontend's existing LP64 type model. No amd64 code or
		   symbol files are emitted and imports are rejected by this driver. *)
		p := T.processor;
		IF p # DevCPVamd64.processor THEN
			T.processor := DevCPVamd64.processor; T.InitDefault
		END;
		T.Init({2});
		typeSize := DevCPB.typSize;
		DevCPB.typSize := DevCPVamd64.TypeSize;
		DevCPP.Module(program);
		IF DevCPM.noerr THEN
			out.ConnectTo(target); nextId := 0; indentation := 0;
			Generate(program); out.ConnectTo(NIL)
		ELSE
			StdLog.String("Component Pascal parse or type error at offset ");
			StdLog.Int(DevCPM.errpos); StdLog.Ln; failed := TRUE
		END;
		T.Close;
		IF p # DevCPVamd64.processor THEN T.processor := p; T.InitDefault END;
		DevCPB.typSize := typeSize;
		DevCPM.Close
	END Translate;

	PROCEDURE Compile* (sourceName: Files.Name);
		VAR loc: Files.Locator; f: Files.File; store: Stores.Store; target: TextModels.Model; res: INTEGER;
	BEGIN
		failed := FALSE;
		loc := Files.dir.This(""); f := Files.dir.Old(loc, sourceName, TRUE);
		IF f = NIL THEN Error("cannot open source"); RETURN END;
		IF f.type = Files.docType THEN Documents.ImportDocument(f, store)
		ELSIF f.type = "cp" THEN StdTextConv.ImportUtf8(f, store)
		ELSE Error("expected a .cp or .odc source file"); RETURN
		END;
		IF ~(store IS TextViews.View) THEN Error("source is not a text document"); RETURN END;
		target := TextModels.dir.New();
		Translate(store(TextViews.View).ThisModel(), target);
		IF ~failed THEN
			f := Files.dir.New(loc, Files.dontAsk);
			IF f = NIL THEN Error("cannot create generated C"); RETURN END;
			StdTextConv.ExportUtf8(TextViews.dir.New(target), f);
			f.Register("Output", "c", Files.dontAsk, res);
			IF res # 0 THEN Error("cannot register generated C")
			ELSE StdLog.String("arm64 C translation complete"); StdLog.Ln
			END;
			f.Close
		END
	END Compile;

END DevArm64C.
