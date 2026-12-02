MODULE DevArm64C;
(** C backend for scalar Component Pascal programs and native modules.
    License: The 2-Clause BSD License (see LICENSE.txt). *)

	IMPORT DevCPM, T := DevCPT, DevCPB, DevCPP, DevCPVamd64, DevCPE,
		Files, Documents, Stores, StdLog, StdTextConv, TextModels, TextViews, TextMappers;

	CONST
		(* Frontend object modes and node classes, documented in DevCPT. *)
		var = 1; varPar = 2; con = 3; typ = 5; localProc = 6; exportedProc = 7; importedMod = 11;
		nVar = 0; nVarPar = 1; nConst = 7; nProc = 9; nMon = 11; nDy = 12; nCall = 13;
		nAssign = 19; nIf = 20; nWhile = 22; nRepeat = 23; nLoop = 24;
		nExit = 25; nReturn = 26; nTrap = 28;
		(* Operators from DevCPB. *)
		times = 1; div = 3; mod = 4; and = 5; plus = 6; minus = 7; or = 8;
		eql = 9; neq = 10; lss = 11; leq = 12; gtr = 13; geq = 14;
		conv = 20; abs = 21; odd = 23; not = 33;

	TYPE
		Args = ARRAY 32 OF INTEGER;
		Unit = POINTER TO RECORD
			name: T.Name;
			next: Unit
		END;

	VAR out: TextMappers.Formatter; nextId, indentation: INTEGER;
		failed, moduleMode: BOOLEAN;
		importCount, exportCount: INTEGER;
		outputName: Files.Name;
		compiled: Unit;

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

	PROCEDURE Parameters (f: T.Object; named: BOOLEAN);
	BEGIN
		IF f = NIL THEN Put("void") END;
		WHILE f # NIL DO
			CType(f.typ);
			IF f.mode = varPar THEN Put(" *") ELSE Put(" ") END;
			IF named THEN Name("v", f.adr) END;
			f := f.link;
			IF f # NIL THEN Put(", ") END
		END
	END Parameters;

	PROCEDURE Identifier (IN name: ARRAY OF SHORTCHAR; OUT ascii: Files.Name);
		VAR i, c: INTEGER; letter: BOOLEAN;
	BEGIN
		i := 0;
		WHILE (i < LEN(name)) & (name[i] # 0X) DO
			c := ORD(name[i]); letter := (c >= ORD("A")) & (c <= ORD("Z")) OR
				(c >= ORD("a")) & (c <= ORD("z"));
			IF ~(letter OR (i > 0) & ((c >= ORD("0")) & (c <= ORD("9")) OR (c = ORD("_"))))
					OR (i >= LEN(ascii) - 1) THEN
				Error("expected an ASCII module or procedure identifier"); RETURN
			END;
			ascii[i] := CHR(c); INC(i)
		END;
		IF i = 0 THEN Error("expected a nonempty identifier") END;
		ascii[i] := 0X
	END Identifier;

	PROCEDURE Quoted (IN name: ARRAY OF SHORTCHAR);
		VAR ascii: Files.Name;
	BEGIN
		Identifier(name, ascii);
		IF ~failed THEN Put('"'); Put(ascii); Put('"') END
	END Quoted;

	PROCEDURE AlreadyCompiled (IN name: ARRAY OF SHORTCHAR): BOOLEAN;
		VAR unit: Unit;
	BEGIN
		unit := compiled;
		WHILE (unit # NIL) & (unit.name # name) DO unit := unit.next END;
		RETURN unit # NIL
	END AlreadyCompiled;

	PROCEDURE CollectImports (o: T.Object);
		VAR f: T.Object;
	BEGIN
		IF (o = NIL) OR failed THEN RETURN END;
		CollectImports(o.left);
		IF o.used THEN
			IF (o.mode # exportedProc) OR (o.sysflag # 0) OR (o.mnolev >= 0)
					OR ((o.typ.form # T.NoTyp) & ~Scalar(o.typ)) THEN
				Error("only scalar procedures can be imported"); RETURN
			END;
			f := o.link;
			WHILE f # NIL DO
				IF ~Scalar(f.typ) THEN Error("unsupported imported parameter type"); RETURN END;
				f := f.link
			END;
			o.adr := importCount; INC(importCount)
		END;
		CollectImports(o.right)
	END CollectImports;

	PROCEDURE ImportEntries (o: T.Object);
	BEGIN
		IF (o = NIL) OR failed THEN RETURN END;
		ImportEntries(o.left);
		IF o.used THEN
			T.FPrintObj(o);
			Indent; Put("{ "); Quoted(T.GlbMod[-o.mnolev].name^); Put(", ");
			Quoted(o.name^); Put(", "); Number(o.fprint); Put(" },"); out.WriteLn
		END;
		ImportEntries(o.right)
	END ImportEntries;

	PROCEDURE ExportEntries (o: T.Object);
	BEGIN
		IF (o = NIL) OR failed THEN RETURN END;
		ExportEntries(o.left);
		IF o.mode = exportedProc THEN
			T.FPrintObj(o);
			Indent; Put("{ "); Quoted(o.name^); Put(", "); Number(o.fprint);
			IF (o.link = NIL) & (o.typ.form = T.NoTyp) THEN Put(", BB_VOID_COMMAND")
			ELSIF (o.link = NIL) & (o.typ.form = T.Int32) THEN Put(", BB_INTEGER_COMMAND")
			ELSE Put(", BB_PROCEDURE")
			END;
			Put(", (BbProc)"); Name("p", o.adr); Put(" },"); out.WriteLn
		END;
		ExportEntries(o.right)
	END ExportEntries;

	PROCEDURE Descriptor;
		VAR i: INTEGER;
	BEGIN
		IF T.nofGmod > 1 THEN
			Open("static const char *const cp_dependencies[] = {");
			FOR i := 1 TO T.nofGmod - 1 DO
				Indent; Quoted(T.GlbMod[i].name^); Put(","); out.WriteLn
			END;
			DEC(indentation); Line("};")
		END;
		IF importCount # 0 THEN
			Open("static const BbImport cp_imports[] = {");
			FOR i := 1 TO T.nofGmod - 1 DO ImportEntries(T.GlbMod[i].right) END;
			DEC(indentation); Line("};")
		END;
		IF exportCount # 0 THEN
			Open("static const BbExport cp_exports[] = {");
			ExportEntries(T.topScope.right); DEC(indentation); Line("};")
		END;
		Line('__attribute__((visibility("default")))');
		Open("const BbModule bbcp_module_v1 = {");
		Indent; Put("BBCP_MODULE_ABI, "); Quoted(T.SelfName); Put(","); out.WriteLn;
		IF T.nofGmod > 1 THEN
			Indent; Put("cp_dependencies, "); Number(T.nofGmod - 1); Put(","); out.WriteLn
		ELSE Line("0, 0,")
		END;
		IF importCount # 0 THEN
			Indent; Put("cp_imports, cp_slots, "); Number(importCount); Put(","); out.WriteLn
		ELSE Line("0, 0, 0,")
		END;
		IF exportCount # 0 THEN
			Indent; Put("cp_exports, "); Number(exportCount); Put(","); out.WriteLn
		ELSE Line("0, 0,")
		END;
		Line("cp_init, cp_close"); DEC(indentation); Line("};")
	END Descriptor;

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
		IF moduleMode & ~declare & (p = NIL) & (o.vis # 0) & (o.mode # exportedProc) THEN
			Error("only procedures can be exported from a native module"); RETURN
		END;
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
		| importedMod: IF ~moduleMode THEN Error("imports are unsupported") END
		ELSE Error("unsupported declaration")
		END;
		Scope(o.right, p, declare)
	END Scope;

	PROCEDURE ResetGlobals (o: T.Object);
	BEGIN
		IF o = NIL THEN RETURN END;
		ResetGlobals(o.left);
		IF o.mode = var THEN
			Indent; Name("v", o.adr); Put(" = 0"); EndStatement
		END;
		ResetGlobals(o.right)
	END ResetGlobals;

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
		IF (p = NIL) OR (p.mnolev > 0) OR ~(p.mode IN {localProc, exportedProc})
				OR (p.mnolev < 0) & (~moduleMode OR ~p.used) THEN
			Error("expected a module-level scalar procedure"); RETURN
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
		IF p.mnolev < 0 THEN
			Put("(("); CType(p.typ); Put(" (*)("); Parameters(p.link, FALSE);
			Put("))cp_slots["); Number(p.adr); Put("])")
		ELSE Name("p", p.adr)
		END;
		Put("("); i := 0; f := p.link; a := n.right;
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
	BEGIN
		IF moduleMode THEN Put("static ") END;
		CType(p.typ); Put(" "); Name("p", p.adr); Put("(");
		Parameters(p.link, TRUE); Put(")")
	END Signature;

	PROCEDURE Runtime;
	BEGIN
		Line("/* Generated by the BBCP ARM64 C backend. */");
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
		VAR n: T.Node; entry, p: T.Object; i: INTEGER;
	BEGIN
		IF T.SYSimported OR (T.libName # "") OR (~moduleMode & (T.nofGmod # 1)) THEN
			Error("unsupported module imports or external declarations"); RETURN
		END;
		IF moduleMode THEN
			IF AlreadyCompiled(T.SelfName) THEN Error("duplicate module"); RETURN END;
			Identifier(T.SelfName, outputName);
			FOR i := 1 TO T.nofGmod - 1 DO
				IF ~AlreadyCompiled(T.GlbMod[i].name^) THEN
					Error("imports must be compiled first in this batch"); RETURN
				END;
				CollectImports(T.GlbMod[i].right)
			END;
			IF failed THEN RETURN END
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
				IF p.mode = exportedProc THEN INC(exportCount) END;
				IF p.name^ = "Main" THEN entry := p END
			END;
			n := n.link
		END;
		IF failed THEN RETURN END;
		IF ~moduleMode & ((entry = NIL) OR (entry.mode # exportedProc) OR (entry.link # NIL)
				OR (entry.typ.form # T.Int32)) THEN
			Error("expected PROCEDURE Main* (): INTEGER"); RETURN
		END;

		Runtime;
		IF moduleMode THEN
			Line('#include "module.h"');
			IF importCount # 0 THEN
				Put("static BbProc cp_slots["); Number(importCount); Put("]"); EndStatement
			END
		END;
		Scope(T.topScope.right, NIL, TRUE);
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
		Open("static void cp_init(void) {");
		IF moduleMode THEN ResetGlobals(T.topScope.right) END;
		Statements(program.right, 0); End;
		Open("static void cp_close(void) {"); Statements(program.link, 0); End;
		IF moduleMode THEN Descriptor
		ELSE
			Open("int main(void) {"); Line("cp_init();");
			Indent; Put("int status = "); Name("p", entry.adr); Put("()"); EndStatement;
			Line("cp_close();"); Line("return status;"); End
		END
	END Generate;

	PROCEDURE Translate (source, target: TextModels.Model);
		VAR program: T.Node; reader: TextModels.Reader; p: SHORTINT; extended, changed: BOOLEAN; unit: Unit;
			typeSize: PROCEDURE (typ: T.Struct);
	BEGIN
		reader := source.NewReader(NIL);
		DevCPM.Init(reader, StdLog.text);
		(* Reuse the frontend's existing LP64 type model and portable symbol format. *)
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
			importCount := 0; exportCount := 0;
			Generate(program); out.ConnectTo(NIL);
			IF moduleMode & ~failed THEN
				T.Export(extended, changed);
				IF DevCPM.noerr THEN
					DevCPM.RegisterNewSym;
					NEW(unit); unit.name := T.SelfName; unit.next := compiled; compiled := unit
				ELSE Error("could not write native module symbol file")
				END
			END
		ELSE
			StdLog.String("Component Pascal parse or type error at offset ");
			StdLog.Int(DevCPM.errpos); StdLog.Ln; failed := TRUE
		END;
		T.Close;
		IF p # DevCPVamd64.processor THEN T.processor := p; T.InitDefault END;
		DevCPB.typSize := typeSize;
		DevCPM.Close
	END Translate;

	PROCEDURE CompileFile (sourceName: Files.Name);
		VAR loc: Files.Locator; f: Files.File; store: Stores.Store; target: TextModels.Model; res: INTEGER;
	BEGIN
		failed := FALSE; outputName := "Output";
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
			f.Register(outputName, "c", Files.dontAsk, res);
			IF res # 0 THEN Error("cannot register generated C")
			ELSE StdLog.Ln; StdLog.String("arm64 C translation complete"); StdLog.Ln
			END;
			f.Close
		END
	END CompileFile;

	PROCEDURE Compile* (sourceName: Files.Name);
	BEGIN moduleMode := FALSE; CompileFile(sourceName)
	END Compile;

	PROCEDURE CompileModule* (sourceName: Files.Name);
	BEGIN moduleMode := TRUE; CompileFile(sourceName)
	END CompileModule;

END DevArm64C.
