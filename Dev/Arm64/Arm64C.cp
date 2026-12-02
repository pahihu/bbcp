MODULE DevArm64C;
(** C backend for Component Pascal programs and native modules.
    License: The 2-Clause BSD License (see LICENSE.txt). *)

	IMPORT DevCPM, T := DevCPT, DevCPB, DevCPP, DevCPVamd64, DevCPE,
		Files, Documents, Stores, Utf, StdLog, StdTextConv, TextModels, TextViews, TextMappers;

	CONST
		(* Frontend object modes and node classes, documented in DevCPT. *)
		var = 1; varPar = 2; con = 3; typ = 5; localProc = 6; exportedProc = 7;
		inlineProc = 9; importedMod = 11;
		ccall = -10; get = 24;
		field = 4; arr = 2; openArr = 3; rec = 4; inPar = 3;
		nVar = 0; nVarPar = 1; nField = 2; nDeref = 3; nIndex = 4; nConst = 7; nProc = 9; nRange = 10; nMon = 11; nDy = 12; nCall = 13;
		nInitType = 14; nEnter = 18; nAssign = 19; nIf = 20; nCase = 21; nWhile = 22; nRepeat = 23; nLoop = 24;
		nExit = 25; nReturn = 26; nTrap = 28;
		(* Operators from DevCPB. *)
		times = 1; slash = 2; div = 3; mod = 4; and = 5; plus = 6; minus = 7; or = 8;
		eql = 9; neq = 10; lss = 11; leq = 12; gtr = 13; geq = 14;
		member = 15; ash = 17; msk = 18; len = 19;
		conv = 20; adr = 24; bit = 26; reinterpret = 29; abs = 21; odd = 23; not = 33;

	TYPE
		Args = ARRAY 32 OF INTEGER;
		TypeInfo = POINTER TO RECORD
			typ: T.Struct;
			id: INTEGER;
			written: BOOLEAN;
			next: TypeInfo
		END;
		ProcInfo = POINTER TO RECORD
			node: T.Node;
			slots: INTEGER;
			next: ProcInfo
		END;
		Unit = POINTER TO RECORD
			name: T.Name;
			next: Unit
		END;

	VAR out: TextMappers.Formatter; nextId, indentation: INTEGER;
		failed, moduleMode: BOOLEAN;
		importCount, exportCount, dependencyCount: INTEGER;
		outputName: Files.Name;
		compiled: Unit;
		types: TypeInfo;
		procedures, current: ProcInfo;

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
	BEGIN RETURN (t # NIL) & (t.form IN {T.Byte, T.Bool, T.Int8, T.Int16, T.Int32, T.Int64, T.Real32, T.Real64, T.Char8, T.Char16, T.Set})
	END Scalar;

	PROCEDURE RealType (t: T.Struct): BOOLEAN;
	BEGIN RETURN t.form IN {T.Real32, T.Real64}
	END RealType;

	PROCEDURE FindType (t: T.Struct): TypeInfo;
		VAR info: TypeInfo;
	BEGIN
		info := types;
		WHILE (info # NIL) & (info.typ # t) DO info := info.next END;
		RETURN info
	END FindType;

	PROCEDURE PrepareType (t: T.Struct);
		VAR info: TypeInfo; f: T.Object;
	BEGIN
		IF failed OR (t = NIL) THEN RETURN END;
		IF Scalar(t) OR (t.form IN {T.NoTyp, T.NilTyp}) THEN RETURN END;
		IF FindType(t) # NIL THEN RETURN END;
		NEW(info); info.typ := t; info.id := Fresh(); info.next := types; types := info;
		IF t.form = T.Pointer THEN
			IF (t.BaseTyp # NIL) & (t.BaseTyp.form # T.Undef) THEN PrepareType(t.BaseTyp) END
		ELSIF t.form = T.ProcTyp THEN
			IF (t.sysflag # 0) & (t.sysflag # ccall) OR (t.BaseTyp.form = T.Comp) THEN
				Error("unsupported procedure type"); RETURN
			END;
			PrepareType(t.BaseTyp); f := t.link;
			WHILE f # NIL DO PrepareType(f.typ); f := f.link END
		ELSIF t.form = T.Comp THEN
			CASE t.comp OF
			| arr:
				IF t.n <= 0 THEN Error("invalid fixed array size") END;
				PrepareType(t.BaseTyp)
			| openArr:
				IF (t.BaseTyp.comp = openArr) OR t.untagged THEN
					Error("only one-dimensional tagged open arrays are supported")
				ELSE PrepareType(t.BaseTyp)
				END
			| rec:
				IF (t.sysflag # 0) OR (t.link = NIL) & (t.BaseTyp = NIL) THEN
					Error("records require default layout and at least one field"); RETURN
				END;
				PrepareType(t.BaseTyp);
				f := t.link;
				WHILE (f # NIL) & (f.mode = field) DO PrepareType(f.typ); f := f.link END;
				IF f # NIL THEN Error("record methods are unsupported"); RETURN END;
				IF ~failed THEN DevCPVamd64.TypeSize(t) END
			ELSE Error("unsupported compound type")
			END
		ELSE Error("unsupported type")
		END
	END PrepareType;

	PROCEDURE CType (t: T.Struct);
		VAR info: TypeInfo;
	BEGIN
		CASE t.form OF
		| T.Byte, T.Int8: Put("signed char")
		| T.Int16: Put("short")
		| T.Char8: Put("unsigned char")
		| T.Char16: Put("unsigned short")
		| T.Bool: Put("unsigned char")
		| T.Int32: Put("int")
		| T.Int64: Put("long long")
		| T.Set: Put("unsigned")
		| T.Real32: Put("float")
		| T.Real64: Put("double")
		| T.NoTyp: Put("void")
		| T.NilTyp, T.Pointer: Put("void *")
		| T.ProcTyp:
			info := FindType(t);
			IF info = NIL THEN Error("missing definition for procedure type")
			ELSE Name("cp_proc", info.id)
			END
		| T.Comp:
			IF t.comp = openArr THEN Put("struct cp_array")
			ELSE
				info := FindType(t);
				IF info = NIL THEN Error("missing definition for compound type")
				ELSE Put("struct "); Name("cp_type", info.id)
				END
			END
		ELSE Error("unsupported C type")
		END
	END CType;

	PROCEDURE Parameters (f: T.Object; named: BOOLEAN);
	BEGIN
		IF f = NIL THEN Put("void") END;
		WHILE f # NIL DO
			CType(f.typ);
			IF (f.mode = varPar) & (f.typ.comp # openArr) THEN Put(" *") ELSE Put(" ") END;
			IF named THEN Name("v", f.adr) END;
			f := f.link;
			IF f # NIL THEN Put(", ") END
		END
	END Parameters;

	PROCEDURE Identifier (IN name: ARRAY OF SHORTCHAR; native: BOOLEAN; OUT ascii: Files.Name);
		VAR i, c: INTEGER; letter: BOOLEAN;
	BEGIN
		i := 0;
		WHILE (i < LEN(name)) & (name[i] # 0X) DO
			c := ORD(name[i]); letter := (c >= ORD("A")) & (c <= ORD("Z")) OR
				(c >= ORD("a")) & (c <= ORD("z"));
			IF ~(letter OR native & (c = ORD("_")) OR (i > 0) & ((c >= ORD("0")) & (c <= ORD("9")) OR (c = ORD("_"))))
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
		Identifier(name, FALSE, ascii);
		IF ~failed THEN Put('"'); Put(ascii); Put('"') END
	END Quoted;

	PROCEDURE FieldName (f: T.Object);
		VAR name: Files.Name;
	BEGIN
		Identifier(f.name^, FALSE, name); Put("f_"); Put(name)
	END FieldName;

	PROCEDURE ^ EndStatement;

	PROCEDURE Padding (offset, gap: INTEGER);
	BEGIN
		IF gap > 0 THEN
			Indent; Put("unsigned char "); Name("pad", offset); Put("["); Number(gap); Put("]"); EndStatement
		END
	END Padding;

	PROCEDURE DefineType (t: T.Struct);
		VAR f: T.Object; info: TypeInfo; offset: INTEGER;
	BEGIN
		IF (t = NIL) OR failed OR ~(t.form IN {T.Comp, T.ProcTyp}) OR (t.comp = openArr) THEN RETURN END;
		info := FindType(t);
		IF info.written THEN RETURN END;
		info.written := TRUE;
		IF t.form = T.ProcTyp THEN
			DefineType(t.BaseTyp); f := t.link;
			WHILE f # NIL DO DefineType(f.typ); f := f.link END;
			Put("typedef "); CType(t.BaseTyp); Put(" (*"); CType(t); Put(")(");
			Parameters(t.link, FALSE); Put(")"); EndStatement; RETURN
		END;
		DefineType(t.BaseTyp);
		IF t.comp = rec THEN
			f := t.link;
			WHILE f # NIL DO DefineType(f.typ); f := f.link END
		END;
		CType(t); Put(" {"); out.WriteLn; INC(indentation);
		IF t.comp = rec THEN
			offset := 0;
			IF t.BaseTyp # NIL THEN
				Indent; CType(t.BaseTyp); Put(" base"); EndStatement;
				offset := t.BaseTyp.size
			END;
			f := t.link;
			WHILE f # NIL DO
				Padding(offset, f.adr - offset);
				Indent; CType(f.typ); Put(" "); FieldName(f); EndStatement;
				offset := f.adr + f.typ.size; f := f.link
			END;
			Padding(offset, t.size - offset);
			DEC(indentation);
			Put("} __attribute__((aligned("); Number(MIN(t.size, t.align)); Put(")))"); EndStatement;
			Put("_Static_assert(sizeof("); CType(t); Put(') == '); Number(t.size);
			Put(', "record size")'); EndStatement;
			f := t.link;
			WHILE f # NIL DO
				Put("_Static_assert(__builtin_offsetof("); CType(t); Put(", "); FieldName(f);
				Put(") == "); Number(f.adr); Put(', "record field offset")'); EndStatement; f := f.link
			END
		ELSE
			Indent; CType(t.BaseTyp); Put(" data["); Number(t.n); Put("]"); EndStatement;
			DEC(indentation); Line("};")
		END
	END DefineType;

	PROCEDURE AlreadyCompiled (IN name: ARRAY OF SHORTCHAR): BOOLEAN;
		VAR unit: Unit;
	BEGIN
		unit := compiled;
		WHILE (unit # NIL) & (unit.name # name) DO unit := unit.next END;
		RETURN unit # NIL
	END AlreadyCompiled;

	PROCEDURE Foreign (o: T.Object): BOOLEAN;
	BEGIN
		RETURN (o.mnolev < 0) & (T.GlbMod[-o.mnolev].library # NIL)
	END Foreign;

	PROCEDURE BoundaryType (t: T.Struct; native: BOOLEAN): BOOLEAN;
		VAR f: T.Object;
	BEGIN
		IF native & (t.form = T.ProcTyp) THEN
			IF (t.sysflag # ccall) OR
					~(Scalar(t.BaseTyp) OR (t.BaseTyp.form IN {T.NoTyp, T.Pointer})) THEN RETURN FALSE END;
			f := t.link;
			WHILE f # NIL DO
				IF ~(Scalar(f.typ) OR (f.typ.form = T.Pointer)) OR (f.sysflag # 0) THEN RETURN FALSE END;
				f := f.link
			END;
			RETURN TRUE
		END;
		RETURN Scalar(t) OR (native & (t.form = T.Pointer))
			OR (~native & (t.comp = openArr) & ~t.untagged & Scalar(t.BaseTyp))
	END BoundaryType;

	PROCEDURE CheckSignature (p: T.Object; native: BOOLEAN);
		VAR f: T.Object;
	BEGIN
		IF (p.typ.form # T.NoTyp) & (~BoundaryType(p.typ, native) OR (p.typ.form = T.Comp)) THEN
			Error("unsupported exported or foreign result type"); RETURN
		END;
		PrepareType(p.typ);
		f := p.link;
		WHILE f # NIL DO
			IF ~BoundaryType(f.typ, native) OR (f.sysflag # 0) OR
					(f.typ.comp = openArr) & (f.mode # varPar) THEN
				Error("unsupported exported or foreign parameter type"); RETURN
			END;
			PrepareType(f.typ); f := f.link
		END
	END CheckSignature;

	PROCEDURE CollectImports (o: T.Object);
	BEGIN
		IF (o = NIL) OR failed THEN RETURN END;
		CollectImports(o.left);
		IF o.used THEN
			IF Foreign(o) THEN
				IF (o.mode = exportedProc) & (o.sysflag = ccall) & (o.library = NIL) THEN
					CheckSignature(o, TRUE); o.adr := Fresh()
				ELSIF ~((o.mode = con) & Scalar(o.typ) OR (o.mode = typ) & BoundaryType(o.typ, TRUE)) THEN
					Error("foreign declarations require a supported ccall signature or scalar constant")
				END
			ELSIF (o.mode = exportedProc) & (o.sysflag = 0) THEN
				CheckSignature(o, FALSE); o.adr := importCount; INC(importCount)
			ELSE Error("unsupported native module import")
			END
		END;
		CollectImports(o.right)
	END CollectImports;

	PROCEDURE ForeignDeclarations (o: T.Object);
		VAR symbol: Files.Name;
	BEGIN
		IF (o = NIL) OR failed THEN RETURN END;
		ForeignDeclarations(o.left);
		IF o.used & (o.mode = exportedProc) THEN
			IF o.entry # NIL THEN Identifier(o.entry^, TRUE, symbol)
			ELSE Identifier(o.name^, TRUE, symbol)
			END;
			Put("extern "); CType(o.typ); Put(" "); Name("cp_native", o.adr);
			Put("("); Parameters(o.link, FALSE); Put(') __asm__(CP_C_SYMBOL "'); Put(symbol); Put('")');
			EndStatement
		END;
		ForeignDeclarations(o.right)
	END ForeignDeclarations;

	PROCEDURE InterfaceFingerprint (p: T.Object): INTEGER;
		VAR f: T.Object; fp: INTEGER; hasBoolean: BOOLEAN;
	BEGIN
		T.FPrintObj(p); fp := p.fprint;
		hasBoolean := p.typ.form = T.Bool; f := p.link;
		WHILE f # NIL DO
			hasBoolean := hasBoolean OR (f.typ.form = T.Bool); f := f.link
		END;
		(* Earlier scalar images used C int for BOOLEAN. Never bind a call
		   across these layouts, even when the source fingerprint agrees. *)
		IF hasBoolean THEN DevCPM.FPrint(fp, 8) END;
		RETURN fp
	END InterfaceFingerprint;

	PROCEDURE ImportEntries (o: T.Object);
	BEGIN
		IF (o = NIL) OR failed THEN RETURN END;
		ImportEntries(o.left);
		IF o.used THEN
			Indent; Put("{ "); Quoted(T.GlbMod[-o.mnolev].name^); Put(", ");
			Quoted(o.name^); Put(", "); Number(InterfaceFingerprint(o)); Put(" },"); out.WriteLn
		END;
		ImportEntries(o.right)
	END ImportEntries;

	PROCEDURE ExportEntries (o: T.Object);
	BEGIN
		IF (o = NIL) OR failed THEN RETURN END;
		ExportEntries(o.left);
		IF (o.mode = exportedProc) & (o.vis # 0) THEN
			Indent; Put("{ "); Quoted(o.name^); Put(", "); Number(InterfaceFingerprint(o));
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
		IF dependencyCount # 0 THEN
			Open("static const char *const cp_dependencies[] = {");
			FOR i := 1 TO T.nofGmod - 1 DO
				IF T.GlbMod[i].library = NIL THEN
					Indent; Quoted(T.GlbMod[i].name^); Put(","); out.WriteLn
				END
			END;
			DEC(indentation); Line("};")
		END;
		IF importCount # 0 THEN
			Open("static const BbImport cp_imports[] = {");
			FOR i := 1 TO T.nofGmod - 1 DO
				IF T.GlbMod[i].library = NIL THEN ImportEntries(T.GlbMod[i].right) END
			END;
			DEC(indentation); Line("};")
		END;
		IF exportCount # 0 THEN
			Open("static const BbExport cp_exports[] = {");
			ExportEntries(T.topScope.right); DEC(indentation); Line("};")
		END;
		Line('__attribute__((visibility("default")))');
		Open("const BbModule bbcp_module_v1 = {");
		Indent; Put("BBCP_MODULE_ABI, "); Quoted(T.SelfName); Put(","); out.WriteLn;
		IF dependencyCount # 0 THEN
			Indent; Put("cp_dependencies, "); Number(dependencyCount); Put(","); out.WriteLn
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

	PROCEDURE TempDecl (id: INTEGER; t: T.Struct);
	BEGIN
		Indent;
		IF t.form IN {T.Real32, T.Real64, T.Comp, T.Pointer, T.NilTyp, T.Set, T.ProcTyp} THEN CType(t)
		ELSE Put("long long")
		END;
		Put(" "); Temp(id);
		IF t.form = T.NilTyp THEN Put(" __attribute__((unused))") END;
		Put(" = ")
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
		ELSIF t.form = T.Char8 THEN Put("cp_char("); Temp(id); Put(", 255)")
		ELSIF t.form = T.Char16 THEN Put("cp_char("); Temp(id); Put(", 65535)")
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
			IF (T.libName = "") OR ~((o.mode = con) & Scalar(o.typ)
					OR (o.mode = typ) & BoundaryType(o.typ, TRUE)) THEN
				Error("unsupported module export"); RETURN
			END
		END;
		CASE o.mode OF
		| var, varPar:
			IF ~declare THEN
				PrepareType(o.typ); o.adr := Fresh();
				IF p # NIL THEN o.linkadr := current.slots; INC(current.slots) END;
				IF (o.typ.comp = openArr) & ((o.mode # varPar) OR ~ParamOf(p, o)) THEN
					Error("open arrays require a reference parameter")
				END
			ELSIF ~ParamOf(p, o) THEN
				Indent;
				IF p = NIL THEN Put("static ") END;
				CType(o.typ); Put(" "); Name("v", o.adr); Put(" = {0}"); EndStatement
			END
		| typ: (* Emit types on demand from declarations that use them. *)
		| con, localProc, exportedProc:
		| inlineProc: Error("machine-code procedures need an ARM64 implementation")
		| importedMod: IF ~moduleMode THEN Error("imports are unsupported") END
		ELSE Error("unsupported declaration")
		END;
		Scope(o.right, p, declare)
	END Scope;

	PROCEDURE FrameSlots (o: T.Object);
	BEGIN
		IF o = NIL THEN RETURN END;
		FrameSlots(o.left);
		IF o.mode IN {var, varPar} THEN
			Indent; Put("cp_locals["); Number(o.linkadr); Put("] = ");
			IF (o.mode # varPar) OR (o.typ.comp = openArr) THEN Put("&") END;
			Name("v", o.adr); EndStatement
		END;
		FrameSlots(o.right)
	END FrameSlots;

	PROCEDURE FrameAt (level: INTEGER);
		VAR i: INTEGER;
	BEGIN
		IF (current = NIL) OR (level < 1) OR (level > current.node.obj.mnolev + 1) THEN
			Error("invalid lexical frame"); RETURN
		END;
		Put("(&cp_frame)");
		FOR i := level TO current.node.obj.mnolev DO Put("->parent") END
	END FrameAt;

	PROCEDURE ResetGlobals (o: T.Object);
	BEGIN
		IF o = NIL THEN RETURN END;
		ResetGlobals(o.left);
		IF o.mode = var THEN
			Indent; Name("v", o.adr); Put(" = ("); CType(o.typ); Put("){0}"); EndStatement
		END;
		ResetGlobals(o.right)
	END ResetGlobals;

	PROCEDURE Designator (n: T.Node): BOOLEAN;
	BEGIN
		RETURN (n # NIL) & (n.class IN {nVar, nVarPar, nField, nDeref, nIndex})
	END Designator;

	PROCEDURE ^ Expr (n: T.Node): INTEGER;

	PROCEDURE Length (t: T.Struct; base: INTEGER);
	BEGIN
		IF t.comp = arr THEN Number(t.n)
		ELSE Name("a", base); Put("->length")
		END
	END Length;

	PROCEDURE FieldPath (f: T.Object; t: T.Struct);
		VAR item: T.Object;
	BEGIN
		WHILE t # NIL DO
			item := t.link;
			WHILE (item # NIL) & (item # f) DO item := item.link END;
			IF item # NIL THEN FieldName(f); RETURN END;
			t := t.BaseTyp; Put("base.")
		END;
		Error("field is missing from its record")
	END FieldPath;

	PROCEDURE Address (n: T.Node): INTEGER;
		VAR id, base, index: INTEGER;
	BEGIN
		IF failed THEN RETURN 0 END;
		IF ~Designator(n) THEN Error("expected an addressable designator"); RETURN 0 END;
		base := 0; index := 0;
		CASE n.class OF
		| nField, nIndex:
			base := Address(n.left);
			IF n.class = nIndex THEN index := Expr(n.right) END
		| nDeref:
			IF n.subcl # 0 THEN Error("string dereference is unsupported"); RETURN 0 END;
			base := Expr(n.left)
		| nVar, nVarPar:
			IF n.obj.mnolev < 0 THEN Error("imported variables are unsupported"); RETURN 0 END
		END;
		IF failed THEN RETURN 0 END;
		id := Fresh(); Indent; CType(n.typ); Put(" *"); Name("a", id); Put(" = ");
		CASE n.class OF
		| nVar, nVarPar:
			IF (current # NIL) & (n.obj.mnolev > 0) & (n.obj.mnolev <= current.node.obj.mnolev) THEN
				FrameAt(n.obj.mnolev); Put("->slots["); Number(n.obj.linkadr); Put("]")
			ELSE
				IF (n.obj.mode # varPar) OR (n.typ.comp = openArr) THEN Put("&") END;
				Name("v", n.obj.adr)
			END
		| nField:
			Put("&"); Name("a", base); Put("->"); FieldPath(n.obj, n.left.typ)
		| nDeref:
			Put("cp_nonnull("); Temp(base); Put(")")
		| nIndex:
			IF n.left.typ.comp = openArr THEN
				Put("&(("); CType(n.typ); Put(" *)"); Name("a", base); Put("->data)[")
			ELSE Put("&"); Name("a", base); Put("->data[")
			END;
			Put("cp_index("); Temp(index); Put(", "); Length(n.left.typ, base); Put(")]")
		END;
		EndStatement;
		RETURN id
	END Address;

	PROCEDURE ReadAddress (id: INTEGER);
	BEGIN Put("*"); Name("a", id)
	END ReadAddress;

	PROCEDURE StringConstant (n: T.Node): BOOLEAN;
	BEGIN RETURN (n.class = nConst) & (n.typ.form IN {T.String8, T.String16})
	END StringConstant;

	PROCEDURE ConstantValue (n: T.Node): T.Const;
	BEGIN
		IF n.obj = NIL THEN RETURN n.conval ELSE RETURN n.obj.conval END
	END ConstantValue;

	PROCEDURE StringData (n: T.Node): INTEGER;
		VAR c: T.Const; id, i, res: INTEGER; wide: POINTER TO ARRAY OF CHAR;
	BEGIN
		c := ConstantValue(n); id := Fresh();
		IF (c = NIL) OR (c.ext = NIL) OR (c.intval2 < 1) THEN Error("invalid string literal"); RETURN 0 END;
		IF n.typ.form = T.String16 THEN
			NEW(wide, c.intval2);
			Utf.Utf8ToString(c.ext^, wide^, res);
			IF res # 0 THEN Error("invalid wide string literal"); RETURN 0 END
		END;
		Indent; Put("static unsigned ");
		IF wide = NIL THEN Put("char ") ELSE Put("short ") END;
		Name("s", id); Put("[] = {");
		FOR i := 0 TO c.intval2 - 1 DO
			IF i # 0 THEN Put(", ") END;
			IF wide = NIL THEN Number(ORD(c.ext[i])) ELSE Number(ORD(wide[i])) END
		END;
		Put("}"); EndStatement; RETURN id
	END StringData;

	PROCEDURE ProcedureName (p: T.Object);
	BEGIN
		IF Foreign(p) THEN Name("cp_native", p.adr)
		ELSIF p.mnolev < 0 THEN
			Put("(("); CType(p.typ); Put(" (*)("); Parameters(p.link, FALSE);
			Put("))cp_slots["); Number(p.adr); Put("])")
		ELSE Name("p", p.adr)
		END
	END ProcedureName;

	PROCEDURE ValueFor (n: T.Node; t: T.Struct): INTEGER;
		VAR id: INTEGER;
	BEGIN
		IF (t.form # T.ProcTyp) OR ~((n.class = nProc) OR (n.typ.form = T.NilTyp)) THEN RETURN Expr(n) END;
		id := Fresh(); TempDecl(id, t);
		IF n.class = nProc THEN
			IF (n.obj.mnolev > 0) OR ~(n.obj.mode IN {localProc, exportedProc}) THEN
				Error("nested and inline code procedures cannot be passed by address")
			ELSE ProcedureName(n.obj)
			END
		ELSE Put("0")
		END;
		EndStatement; RETURN id
	END ValueFor;

	PROCEDURE Call (n: T.Node; id: INTEGER);
		VAR p, f, formal: T.Object; a: T.Node; values: Args; i, v, callee: INTEGER;
	BEGIN
		p := NIL; callee := 0;
		IF n.left = NIL THEN Error("missing call designator"); RETURN END;
		IF n.left.class = nProc THEN
			p := n.left.obj;
			IF (p = NIL) OR ~(p.mode IN {localProc, exportedProc})
					OR (p.mnolev < 0) & (~moduleMode OR ~p.used) THEN
				Error("expected a supported procedure"); RETURN
			END;
			formal := p.link
		ELSIF n.left.typ.form = T.ProcTyp THEN
			callee := Expr(n.left); formal := n.left.typ.link;
			Indent; Put("if (!"); Temp(callee); Put(") __builtin_trap()"); EndStatement
		ELSE Error("unsupported call designator"); RETURN
		END;

		i := 0; f := formal; a := n.right;
		WHILE a # NIL DO
			IF (i = LEN(values)) OR (f = NIL) THEN Error("unsupported argument list"); RETURN END;
			IF f.typ.comp = openArr THEN
				IF (f.vis = inPar) & StringConstant(a) &
						((a.typ.form = T.String8) & (f.typ.BaseTyp.form = T.Char8) OR
						 (a.typ.form = T.String16) & (f.typ.BaseTyp.form = T.Char16)) THEN
					values[i] := StringData(a)
				ELSIF (f.mode = varPar) & (a.typ.comp IN {arr, openArr}) & (f.typ.BaseTyp = a.typ.BaseTyp) THEN
					values[i] := Address(a)
				ELSE Error("unsupported open-array argument"); RETURN
				END
			ELSIF f.mode = varPar THEN
				IF Designator(a) & ((a.typ = f.typ) OR (f.typ.comp = rec) & T.Extends(a.typ, f.typ)) THEN
					values[i] := Address(a)
				ELSIF f.vis = inPar THEN
					v := ValueFor(a, f.typ); values[i] := Fresh();
					Indent; CType(f.typ); Put(" "); Name("in", values[i]); Put(" = "); Narrow(f.typ, v); EndStatement;
					Indent; CType(f.typ); Put(" *"); Name("a", values[i]); Put(" = &"); Name("in", values[i]); EndStatement
				ELSE Error("unsupported reference argument"); RETURN
				END
			ELSE values[i] := ValueFor(a, f.typ)
			END;
			INC(i); f := f.link; a := a.link
		END;
		IF id = 0 THEN Indent ELSE TempDecl(id, n.typ) END;
		IF p = NIL THEN Temp(callee) ELSE ProcedureName(p) END;
		Put("(");
		IF (p # NIL) & (p.mnolev > 0) THEN
			FrameAt(p.mnolev); IF p.link # NIL THEN Put(", ") END
		END;
		i := 0; f := formal; a := n.right;
		WHILE a # NIL DO
			IF i # 0 THEN Put(", ") END;
			IF f.typ.comp = openArr THEN
				Put("("); CType(f.typ); Put("){");
				IF StringConstant(a) THEN
					Name("s", values[i]); Put(", "); Number(ConstantValue(a).intval2)
				ELSE
					Name("a", values[i]); Put("->data, "); Length(a.typ, values[i])
				END;
				Put("}")
			ELSIF f.mode = varPar THEN
				IF f.typ.comp = rec THEN Put("("); CType(f.typ); Put(" *)") END;
				Name("a", values[i])
			ELSE Narrow(f.typ, values[i])
			END;
			INC(i); f := f.link; a := a.link
		END;
		Put(")"); EndStatement
	END Call;

	PROCEDURE Const (n: T.Node);
		VAR c: T.Const; high, low: INTEGER;
	BEGIN
		c := ConstantValue(n);
		IF n.typ.form = T.NilTyp THEN Put("0")
		ELSIF n.typ.form = T.Set THEN Number(LONG(ORD(c.setval)) MOD 100000000L); Put("u")
		ELSIF n.typ.form = T.Real32 THEN
			DevCPE.GetRealWord(c, low);
			Put("cp_real32("); Number(LONG(low) MOD 100000000L); Put("u)")
		ELSIF n.typ.form = T.Real64 THEN
			DevCPE.GetRealWords(c, high, low);
			Put("cp_real64(("); Number(LONG(high) MOD 100000000L); Put("ull << 32) | ");
			Number(LONG(low) MOD 100000000L); Put("ull)")
		ELSIF n.typ.form = T.Int64 THEN
			DevCPE.GetLongWords(c, high, low);
			Put("(long long)(((unsigned long long)");
			Number(LONG(high) MOD 100000000L); Put(" << 32) | ");
			Number(LONG(low) MOD 100000000L); Put("ull)")
		ELSE Number(c.intval)
		END
	END Const;

	PROCEDURE Dyadic (n: T.Node; id: INTEGER);
		VAR l, r: INTEGER; op: ARRAY 8 OF CHAR; fn: ARRAY 12 OF CHAR; arithmetic: BOOLEAN;
	BEGIN
		IF n.subcl = len THEN
			l := Address(n.left);
			IF ~(n.left.typ.comp IN {arr, openArr}) THEN Error("LEN requires a supported array"); RETURN END;
			TempDecl(id, n.typ); Length(n.left.typ, l); EndStatement; RETURN
		END;
		l := Expr(n.left);
		IF n.subcl IN {and, or} THEN
			TempDecl(id, n.typ); Temp(l); EndStatement;
			Indent; Put("if (");
			IF n.subcl = or THEN Put("!") END;
			Temp(id); Put(") {"); out.WriteLn; INC(indentation);
			r := Expr(n.right);
			Indent; Temp(id); Put(" = "); Temp(r); EndStatement; End;
			RETURN
		END;
		r := Expr(n.right); TempDecl(id, n.typ);
		IF n.subcl = member THEN
			Put("(cp_bit("); Temp(l); Put(") & "); Temp(r); Put(") != 0"); EndStatement; RETURN
		END;
		IF n.typ.form = T.Set THEN
			CASE n.subcl OF
			| plus: op := " | "
			| minus: op := " & ~"
			| times: op := " & "
			| slash: op := " ^ "
			ELSE Error("unsupported binary set operator"); RETURN
			END;
			Temp(l); Put(op); Temp(r); EndStatement; RETURN
		END;
		arithmetic := FALSE;
		CASE n.subcl OF
		| plus: op := " + "; fn := "cp_add"; arithmetic := TRUE
		| minus: op := " - "; fn := "cp_sub"; arithmetic := TRUE
		| times: op := " * "; fn := "cp_mul"; arithmetic := TRUE
		| slash: op := " / "
		| ash: fn := "cp_ash"; arithmetic := TRUE
		| msk: op := " & ~"
		| div: fn := "cp_div"; arithmetic := TRUE
		| mod: fn := "cp_mod"; arithmetic := TRUE
		| eql: op := " == "
		| neq: op := " != "
		| lss: op := " < "
		| leq: op := " <= "
		| gtr: op := " > "
		| geq: op := " >= "
		ELSE
			Error("unsupported binary operator"); StdLog.Int(n.subcl); StdLog.Ln; RETURN
		END;
		IF arithmetic & ~RealType(n.typ) THEN
			Put(fn); Put("("); Temp(l); Put(", "); Temp(r); Put(")")
		ELSE
			IF n.left.typ.form = T.NilTyp THEN Put("0") ELSE Temp(l) END;
			Put(op);
			IF n.right.typ.form = T.NilTyp THEN Put("0") ELSE Temp(r) END
		END;
		EndStatement
	END Dyadic;

	PROCEDURE ReadDesignator (n: T.Node; id: INTEGER);
		VAR view, storage: T.Struct; a: INTEGER;
	BEGIN
		view := n.typ; storage := view;
		IF (n.class IN {nVar, nVarPar, nField}) & (n.obj # NIL) THEN storage := n.obj.typ END;
		IF storage.form # view.form THEN
			IF ~((storage.form = T.Pointer) & (view.form = T.Int64) OR
				 (storage.form = T.Int64) & (view.form = T.Pointer)) THEN
				Error("unsupported retyped designator"); RETURN
			END
		END;
		n.typ := storage; a := Address(n); n.typ := view;
		TempDecl(id, view);
		IF storage.form # view.form THEN
			IF view.form = T.Pointer THEN Put("(void *)(__UINTPTR_TYPE__)(")
			ELSE Put("(long long)(__UINTPTR_TYPE__)(")
			END;
			ReadAddress(a); Put(")")
		ELSE ReadAddress(a)
		END;
		EndStatement
	END ReadDesignator;

	PROCEDURE Expr (n: T.Node): INTEGER;
		VAR id, value, high: INTEGER;
	BEGIN
		IF failed THEN RETURN 0 END;
		IF (n = NIL) OR (n.typ = NIL) OR ~(Scalar(n.typ) OR (n.typ.form IN {T.Comp, T.Pointer, T.NilTyp, T.ProcTyp})) THEN
			Error("unsupported expression type"); RETURN 0
		END;
		id := Fresh();
		CASE n.class OF
		| nConst: TempDecl(id, n.typ); Const(n); EndStatement
		| nVar, nVarPar, nField, nIndex, nDeref:
			ReadDesignator(n, id)
		| nCall: Call(n, id)
		| nDy: Dyadic(n, id)
		| nRange:
			value := Expr(n.left); high := Expr(n.right);
			TempDecl(id, n.typ); Put("cp_range("); Temp(value); Put(", "); Temp(high); Put(")"); EndStatement
		| nMon:
			IF n.subcl = adr THEN value := Address(n.left) ELSE value := Expr(n.left) END;
			TempDecl(id, n.typ);
			CASE n.subcl OF
			| adr: Put("(long long)(__UINTPTR_TYPE__)"); Name("a", value)
			| bit: Put("cp_bit("); Temp(value); Put(")")
			| reinterpret:
				IF (n.typ.form = T.Pointer) & (n.left.typ.form = T.Int64) THEN
					Put("(void *)(__UINTPTR_TYPE__)"); Temp(value)
				ELSIF (n.typ.form = T.Int64) & (n.left.typ.form = T.Pointer) THEN
					Put("(long long)(__UINTPTR_TYPE__)"); Temp(value)
				ELSE Error("SYSTEM.VAL requires pointer and address types")
				END
			| minus:
				IF RealType(n.typ) THEN Put("-"); Temp(value)
				ELSE Put("cp_sub(0, "); Temp(value); Put(")")
				END
			| abs:
				IF n.typ.form = T.Real32 THEN Put("__builtin_fabsf(")
				ELSIF n.typ.form = T.Real64 THEN Put("__builtin_fabs(")
				ELSE Put("cp_abs(")
				END;
				Temp(value); Put(")")
			| odd: Put("1 & "); Temp(value)
			| not: Put("!"); Temp(value)
			| conv:
				IF (n.left.typ.form = T.Set) & (n.typ.form = T.Int32) THEN
					Put("cp_set_int("); Temp(value); Put(")")
				ELSIF RealType(n.left.typ) & ~RealType(n.typ) THEN
					Put("cp_floor("); Temp(value); Put(")")
				ELSE Narrow(n.typ, value)
				END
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

	PROCEDURE CaseStatement (n: T.Node; exit: INTEGER);
		VAR branch, label: T.Node; selection: INTEGER; first: BOOLEAN;
	BEGIN
		selection := Expr(n.left); branch := n.right.left; first := TRUE;
		WHILE branch # NIL DO
			Indent;
			IF ~first THEN Put("else ") END;
			Put("if ("); label := branch.left;
			WHILE label # NIL DO
				IF label # branch.left THEN Put(" || ") END;
				IF label.conval.intval = label.conval.intval2 THEN
					Temp(selection); Put(" == "); Number(label.conval.intval)
				ELSE
					Put("("); Temp(selection); Put(" >= "); Number(label.conval.intval);
					Put(" && "); Temp(selection); Put(" <= "); Number(label.conval.intval2); Put(")")
				END;
				label := label.link
			END;
			Put(") {"); out.WriteLn; INC(indentation);
			Statements(branch.right, exit); End;
			first := FALSE; branch := branch.link
		END;
		IF ~first THEN Open("else {") END;
		IF n.right.conval.setval # {} THEN Statements(n.right.right, exit)
		ELSE Line("__builtin_trap();")
		END;
		IF ~first THEN End END
	END CaseStatement;

	PROCEDURE Condition (n: T.Node; negate: BOOLEAN);
		VAR value: INTEGER;
	BEGIN
		value := Expr(n);
		Indent; Put("if (");
		IF negate THEN Put("!") END;
		Temp(value); Put(") break"); EndStatement
	END Condition;

	PROCEDURE CharacterWidth (t: T.Struct): INTEGER;
	BEGIN
		IF t.form = T.Char8 THEN RETURN 1
		ELSIF t.form = T.Char16 THEN RETURN 2
		ELSE Error("expected a character type"); RETURN 0
		END
	END CharacterWidth;

	PROCEDURE ArrayData (address: INTEGER);
	BEGIN Name("a", address); Put("->data")
	END ArrayData;

	PROCEDURE CopyString (destination: T.Struct; address: INTEGER; source: T.Node);
		VAR from: INTEGER;
	BEGIN
		WHILE (source.class = nMon) & (source.subcl = conv) DO source := source.left END;
		IF (source.class = nDeref) & (source.subcl = 1) THEN source := source.left END;
		IF ~(destination.comp IN {arr, openArr}) THEN
			Error("string copy requires a character array destination"); RETURN
		END;
		IF StringConstant(source) THEN from := StringData(source)
		ELSIF source.typ.comp IN {arr, openArr} THEN from := Address(source)
		ELSE Error("string copy requires a string or character array"); RETURN
		END;
		Indent; Put("cp_copy_string("); ArrayData(address); Put(", "); Length(destination, address);
		Put(", "); Number(CharacterWidth(destination.BaseTyp)); Put(", ");
		IF StringConstant(source) THEN
			Name("s", from); Put(", "); Number(ConstantValue(source).intval2);
			IF source.typ.form = T.String8 THEN Put(", 1") ELSE Put(", 2") END
		ELSE
			ArrayData(from); Put(", "); Length(source.typ, from);
			Put(", "); Number(CharacterWidth(source.typ.BaseTyp))
		END;
		Put(")"); EndStatement
	END CopyString;

	PROCEDURE Statements (n: T.Node; exit: INTEGER);
		VAR value, label, address: INTEGER; t: T.Struct;
	BEGIN
		WHILE (n # NIL) & ~failed DO
			CASE n.class OF
			| nInitType:
				(* Flat record definitions have no run-time dispatch metadata. *)
			| nAssign:
				address := Address(n.left); t := n.left.typ;
				IF n.subcl = T.newfn THEN
					IF (t.form # T.Pointer) OR (t.BaseTyp = NIL) OR t.untagged THEN
						Error("NEW requires a supported tagged pointer")
					ELSIF t.BaseTyp.comp = openArr THEN
						IF (n.right = NIL) OR (n.right.link # NIL) THEN Error("expected one array length")
						ELSE
							value := Expr(n.right);
							Indent; ReadAddress(address); Put(" = cp_allocate(1, sizeof(");
							CType(t.BaseTyp); Put("))"); EndStatement;
							Indent; Put("(("); CType(t.BaseTyp); Put(" *)"); ReadAddress(address); Put(")->length = ");
							Temp(value); EndStatement;
							Indent; Put("(("); CType(t.BaseTyp); Put(" *)"); ReadAddress(address);
							Put(")->data = cp_allocate("); Temp(value); Put(", sizeof(");
							CType(t.BaseTyp.BaseTyp); Put("))"); EndStatement
						END
					ELSE
						Indent; ReadAddress(address); Put(" = cp_allocate(1, sizeof(");
						CType(t.BaseTyp); Put("))"); EndStatement
					END
				ELSIF n.subcl = get THEN
					IF ~Scalar(t) THEN Error("SYSTEM.GET requires a scalar destination") END;
					value := Expr(n.right);
					Indent; Put("__builtin_memcpy("); Name("a", address);
					Put(", (const void *)(__UINTPTR_TYPE__)"); Temp(value); Put(", sizeof(");
					ReadAddress(address); Put("))"); EndStatement
				ELSIF n.subcl IN {T.inclfn, T.exclfn} THEN
					value := Expr(n.right);
					Indent; ReadAddress(address);
					IF n.subcl = T.inclfn THEN Put(" |= cp_bit(") ELSE Put(" &= ~cp_bit(") END;
					Temp(value); Put(")"); EndStatement
				ELSIF (n.subcl = T.assign) & (n.right.typ.form IN {T.String8, T.String16}) THEN
					CopyString(t, address, n.right)
				ELSIF n.subcl IN {T.assign, T.incfn, T.decfn} THEN
					IF (t.form = T.Comp) & ((t # n.right.typ) OR (t.comp = openArr)) THEN
						Error("compound assignment requires identical fixed types")
					END;
					value := ValueFor(n.right, t);
					IF n.subcl # T.assign THEN
						label := Fresh(); TempDecl(label, n.left.typ);
						IF n.subcl = T.incfn THEN Put("cp_add(") ELSE Put("cp_sub(") END;
						ReadAddress(address); Put(", "); Temp(value); Put(")"); EndStatement;
						value := label
					END;
					Indent; ReadAddress(address); Put(" = "); Narrow(n.left.typ, value); EndStatement
				ELSE Error("unsupported assignment")
				END
			| nCall: Call(n, 0)
			| nIf: IfParts(n.left, n.right, exit)
			| nCase: CaseStatement(n, exit)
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
					value := ValueFor(n.left, n.obj.typ);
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
		IF p.mnolev > 0 THEN
			Put("struct cp_frame *cp_parent");
			IF p.link # NIL THEN Put(", "); Parameters(p.link, TRUE) END
		ELSE Parameters(p.link, TRUE)
		END;
		Put(")")
	END Signature;

	PROCEDURE Runtime;
	BEGIN
		Line("/* Generated by the BBCP ARM64 C backend. */");
		Line('_Static_assert(__CHAR_BIT__ == 8 && sizeof(short) == 2, "short integer widths");');
		Line('_Static_assert(sizeof(int) == 4 && sizeof(long long) == 8, "integer widths");');
		Line("#define CP_INLINE static inline __attribute__((unused))");
		Line("struct cp_frame { struct cp_frame *parent; void **slots; };");
		Line("struct cp_array { void *data; long long length; };");
		Line("#ifdef __APPLE__");
		Line('#define CP_C_SYMBOL "_"');
		Line("#else");
		Line('#define CP_C_SYMBOL ""');
		Line("#endif");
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
		Line("CP_INLINE unsigned cp_char(long long n, unsigned max) {");
		Line("    if (n < 0 || (unsigned long long)n > max) __builtin_trap();");
		Line("    return (unsigned)n;");
		Line("}");
		Line("CP_INLINE float cp_real32(unsigned bits) {");
		Line("    union { unsigned bits; float value; } repr = {bits};");
		Line("    return repr.value;");
		Line("}");
		Line("CP_INLINE double cp_real64(unsigned long long bits) {");
		Line("    union { unsigned long long bits; double value; } repr = {bits};");
		Line("    return repr.value;");
		Line("}");
		Line("CP_INLINE long long cp_floor(double x) {");
		Line("    if (!(x >= -0x1p63 && x < 0x1p63)) __builtin_trap();");
		Line("    long long n = (long long)x;");
		Line("    return n - ((double)n > x);");
		Line("}");
		Line("extern void *calloc(__SIZE_TYPE__, __SIZE_TYPE__);");
		Line("#ifdef BBCP_USE_BOEHM_GC");
		Line("extern void *GC_malloc(__SIZE_TYPE__);");
		Line("#endif");
		Line("CP_INLINE void *cp_nonnull(void *p) { if (!p) __builtin_trap(); return p; }");
		Line("CP_INLINE long long cp_index(long long i, long long length) {");
		Line("    if (i < 0 || i >= length) __builtin_trap();");
		Line("    return i;");
		Line("}");
		Line("CP_INLINE void *cp_allocate(long long n, __SIZE_TYPE__ size) {");
		Line("    if (n <= 0 || (__SIZE_TYPE__)n > (__SIZE_TYPE__)-1 / size) __builtin_trap();");
		Line("    __SIZE_TYPE__ count = (__SIZE_TYPE__)n;");
		Line("#ifdef BBCP_USE_BOEHM_GC");
		Line("    return cp_nonnull(GC_malloc(count * size));");
		Line("#else");
		Line("    return cp_nonnull(calloc(count, size));");
		Line("#endif");
		Line("}");
		Line("CP_INLINE long long cp_ash(long long n, long long shift) {");
		Line("    if (shift <= -63) return n < 0 ? -1 : 0;");
		Line("    if (shift < 0) return cp_div(n, 1ll << -shift);");
		Line("    if (!n) return 0;");
		Line("    if (shift == 63 && n == -1) return -__LONG_LONG_MAX__ - 1;");
		Line("    if (shift >= 63) __builtin_trap();");
		Line("    return cp_mul(n, 1ll << shift);");
		Line("}");
		Line("CP_INLINE void cp_copy_string(void *dst, long long capacity, int dw,");
		Line("                              const void *src, long long length, int sw) {");
		Line("    for (long long i = 0; i < length && i < capacity; ++i) {");
		Line("        unsigned ch = sw == 1 ? ((const unsigned char *)src)[i]");
		Line("                              : ((const unsigned short *)src)[i];");
		Line("        if (dw == 1) ((unsigned char *)dst)[i] = cp_char(ch, 255);");
		Line("        else ((unsigned short *)dst)[i] = ch;");
		Line("        if (!ch) return;");
		Line("    }");
		Line("    __builtin_trap();");
		Line("}");
		Line("CP_INLINE unsigned cp_bit(long long bit) {");
		Line("    if (bit < 0 || bit >= 32) __builtin_trap();");
		Line("    return 1u << bit;");
		Line("}");
		Line("CP_INLINE unsigned cp_range(long long low, long long high) {");
		Line("    unsigned l = cp_bit(low), h = cp_bit(high);");
		Line("    if (low > high) __builtin_trap();");
		Line("    return (h | (h - 1)) & ~(l - 1);");
		Line("}");
		Line("CP_INLINE long long cp_set_int(unsigned bits) {");
		Line("    return (long long)bits - ((bits >> 31) ? 4294967296ll : 0);");
		Line("}");
		out.WriteLn
	END Runtime;

	PROCEDURE RegisterProcedures (n: T.Node; VAR entry: T.Object);
		VAR p: T.Object; info: ProcInfo;
	BEGIN
		WHILE (n # NIL) & ~failed DO
			IF n.class = nEnter THEN
				p := n.obj;
				IF (p = NIL) OR ~(p.mode IN {localProc, exportedProc}) OR (p.sysflag # 0) & ((p.sysflag # ccall) OR (p.mnolev # 0)) THEN
					Error("unsupported procedure declaration"); RETURN
				END;
				NEW(info); info.node := n; info.next := procedures; procedures := info; current := info;
				PrepareType(p.typ); p.adr := Fresh(); Scope(p.scope.right, p, FALSE);
				IF (p.mode = exportedProc) & (p.vis # 0) THEN
					IF moduleMode THEN CheckSignature(p, FALSE) END;
					INC(exportCount)
				END;
				IF (p.mnolev = 0) & (p.name^ = "Main") THEN entry := p END;
				RegisterProcedures(n.left, entry)
			ELSIF n.class # nInitType THEN Error("unsupported declaration node")
			END;
			n := n.link
		END
	END RegisterProcedures;

	PROCEDURE WriteProcedures;
		VAR p: T.Object; info: ProcInfo;
	BEGIN
		info := procedures;
		WHILE (info # NIL) & ~failed DO
			Signature(info.node.obj); EndStatement; info := info.next
		END;
		info := procedures;
		WHILE (info # NIL) & ~failed DO
			current := info; p := info.node.obj;
			out.WriteLn; Signature(p); Put(" {"); out.WriteLn; INC(indentation);
			Scope(p.scope.right, p, TRUE);
			Indent; Put("void *cp_locals["); Number(MAX(1, info.slots)); Put("]"); EndStatement;
			FrameSlots(p.scope.right);
			Indent; Put("struct cp_frame cp_frame __attribute__((unused)) = {");
			IF p.mnolev > 0 THEN Put("cp_parent") ELSE Put("0") END;
			Put(", cp_locals}"); EndStatement;
			Statements(info.node.right, 0);
			IF p.typ.form # T.NoTyp THEN Line("__builtin_trap();") END;
			End; info := info.next
		END;
		current := NIL
	END WriteProcedures;

	PROCEDURE Generate (program: T.Node);
		VAR entry: T.Object; i: INTEGER; info: TypeInfo;
	BEGIN
		IF ~moduleMode & ((T.nofGmod # 1) OR (T.libName # "")) THEN
			Error("unsupported module imports or external declarations"); RETURN
		END;
		IF moduleMode THEN
			IF AlreadyCompiled(T.SelfName) THEN Error("duplicate module"); RETURN END;
			Identifier(T.SelfName, FALSE, outputName);
			FOR i := 1 TO T.nofGmod - 1 DO
				IF ~AlreadyCompiled(T.GlbMod[i].name^) THEN
					Error("imports must be compiled first in this batch"); RETURN
				END;
				IF T.GlbMod[i].library = NIL THEN INC(dependencyCount) END;
				CollectImports(T.GlbMod[i].right)
			END;
			IF failed THEN RETURN END
		END;
		Scope(T.topScope.right, NIL, FALSE);
		entry := NIL; RegisterProcedures(program.left, entry);
		IF failed THEN RETURN END;
		IF ~moduleMode & ((entry = NIL) OR (entry.mode # exportedProc) OR (entry.vis = 0) OR (entry.link # NIL)
				OR (entry.typ.form # T.Int32)) THEN
			Error("expected PROCEDURE Main* (): INTEGER"); RETURN
		END;

		Runtime;
		info := types;
		WHILE info # NIL DO
			IF (info.typ.form = T.Comp) & (info.typ.comp # openArr) THEN CType(info.typ); EndStatement END;
			info := info.next
		END;
		info := types;
		WHILE info # NIL DO DefineType(info.typ); info := info.next END;
		IF moduleMode THEN
			Line('#include "module.h"');
			IF importCount # 0 THEN
				Put("static BbProc cp_slots["); Number(importCount); Put("]"); EndStatement
			END
		END;
		FOR i := 1 TO T.nofGmod - 1 DO
			IF T.GlbMod[i].library # NIL THEN ForeignDeclarations(T.GlbMod[i].right) END
		END;
		Scope(T.topScope.right, NIL, TRUE);
		WriteProcedures;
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
			importCount := 0; exportCount := 0; dependencyCount := 0; types := NIL;
			current := NIL; procedures := NIL;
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
