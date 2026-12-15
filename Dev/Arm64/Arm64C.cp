MODULE DevArm64C;
(** C backend for Component Pascal programs and native modules.
    License: The 2-Clause BSD License (see LICENSE.txt). *)

	IMPORT DevCPM, T := DevCPT, DevCPB, DevCPP, DevCPVamd64, DevCPE,
		Files, Documents, Stores, Utf, StdLog, StdTextConv, TextModels, TextViews, TextMappers;

	CONST
		(* Frontend object modes and node classes, documented in DevCPT. *)
		var = 1; varPar = 2; con = 3; typ = 5; localProc = 6; exportedProc = 7;
		inlineProc = 9; importedMod = 11; method = 13;
		ccall = -10; get = 24; put = 25;
		field = 4; arr = 2; openArr = 3; rec = 4; inPar = 3;
		nVar = 0; nVarPar = 1; nField = 2; nDeref = 3; nIndex = 4; nGuard = 5; nConst = 7; nProc = 9; nRange = 10; nMon = 11; nDy = 12; nCall = 13;
		nInitType = 14; nEnter = 18; nAssign = 19; nIf = 20; nCase = 21; nWhile = 22; nRepeat = 23; nLoop = 24;
		nExit = 25; nReturn = 26; nWith = 27; nTrap = 28;
		(* Operators from DevCPB. *)
		times = 1; slash = 2; div = 3; mod = 4; and = 5; plus = 6; minus = 7; or = 8;
		eql = 9; neq = 10; lss = 11; leq = 12; gtr = 13; geq = 14;
		member = 15; is = 16; ash = 17; msk = 18; len = 19;
		conv = 20; adr = 24; bit = 26; reinterpret = 29; abs = 21; odd = 23; not = 33;

	TYPE
		Args = ARRAY 32 OF INTEGER;
		TypeInfo = POINTER TO RECORD
			typ: T.Struct;
			id, nameIndex: INTEGER;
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
		importCount, exportCount, dependencyCount, rootId: INTEGER;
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
				IF t.sysflag # 0 THEN Error("records require default layout"); RETURN END;
				PrepareType(t.BaseTyp);
				f := t.link;
				WHILE (f # NIL) & (f.mode = field) DO
					IF f.typ # T.undftyp THEN PrepareType(f.typ) END;
					f := f.link
				END;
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
			IF f.typ.comp = rec THEN
				IF f.mode = varPar THEN Put("void *") ELSE Put("const void *") END
			ELSE
				CType(f.typ);
				IF (f.mode = varPar) & (f.typ.comp # openArr) THEN Put(" *") ELSE Put(" ") END
			END;
			IF named THEN
				IF (f.typ.comp = rec) & (f.mode # varPar) THEN Name("record_in", f.adr)
				ELSE Name("v", f.adr)
				END
			END;
			IF (f.mode = varPar) & (f.typ.comp = rec) THEN
				Put(", const struct cp_type *");
				IF named THEN Name("tag", f.adr) END
			END;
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
			WHILE (f # NIL) & (f.mode = field) DO DefineType(f.typ); f := f.link END
		END;
		CType(t); Put(" {"); out.WriteLn; INC(indentation);
		IF t.comp = rec THEN
			offset := 0;
			IF t.BaseTyp # NIL THEN
				IF t.BaseTyp.size # 0 THEN
					Indent; CType(t.BaseTyp); Put(" base"); EndStatement
				END;
				offset := t.BaseTyp.size
			END;
			f := t.link;
			WHILE (f # NIL) & (f.mode = field) DO
				IF f.typ # T.undftyp THEN
					Padding(offset, f.adr - offset);
					Indent; CType(f.typ); Put(" "); FieldName(f); EndStatement;
					offset := f.adr + f.typ.size
				END;
				f := f.link
			END;
			Padding(offset, t.size - offset);
			DEC(indentation);
			IF t.size = 0 THEN Line("};")
			ELSE
				Put("} __attribute__((aligned("); Number(MIN(t.size, t.align)); Put(")))"); EndStatement
			END;
			Put("_Static_assert(sizeof("); CType(t); Put(') == '); Number(t.size);
			Put(', "record size")'); EndStatement;
			f := t.link;
			WHILE (f # NIL) & (f.mode = field) DO
				IF f.typ # T.undftyp THEN
					Put("_Static_assert(__builtin_offsetof("); CType(t); Put(", "); FieldName(f);
					Put(") == "); Number(f.adr); Put(', "record field offset")'); EndStatement
				END;
				f := f.link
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
		RETURN Scalar(t) OR (t.form = T.Pointer) OR (~native & (t.comp = rec))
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

	PROCEDURE DataExport (o: T.Object): BOOLEAN;
	BEGIN
		RETURN (o.mode = var) & (Scalar(o.typ) OR (o.typ.form = T.Pointer) OR (o.typ.comp IN {rec, arr}))
			OR (o.mode = con) & Scalar(o.typ)
			OR (o.mode = typ) & ((o.typ.comp IN {arr, rec}) OR (o.typ.form = T.Pointer) OR Scalar(o.typ))
	END DataExport;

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
			ELSIF DataExport(o) THEN
				PrepareType(o.typ); o.adr := importCount; INC(importCount)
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
		IF p.mode # exportedProc THEN
			DevCPM.FPrint(fp, p.mode + 64); RETURN fp
		END;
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
		IF (o.vis # 0) & ((o.mode = exportedProc) OR (T.libName = "") & DataExport(o)) THEN
			Indent; Put("{ "); Quoted(o.name^); Put(", "); Number(InterfaceFingerprint(o));
			IF (o.mode = exportedProc) & (o.link = NIL) & (o.typ.form = T.NoTyp) THEN Put(", BB_VOID_COMMAND")
			ELSIF (o.mode = exportedProc) & (o.link = NIL) & (o.typ.form = T.Int32) THEN Put(", BB_INTEGER_COMMAND")
			ELSE Put(", BB_PROCEDURE")
			END;
			Put(", (BbProc)");
			IF o.mode = var THEN Name("cp_data", o.adr)
			ELSIF o.mode = exportedProc THEN Name("p", o.adr)
			ELSIF (o.mode = typ) & ((o.typ.comp = rec) OR
					(o.typ.form = T.Pointer) & (o.typ.BaseTyp # NIL) & (o.typ.BaseTyp.comp = rec)) THEN
				Name("cp_record", o.adr)
			ELSE Put("cp_type_marker")
			END;
			Put(" },"); out.WriteLn
		END;
		ExportEntries(o.right)
	END ExportEntries;

	PROCEDURE RecordType (t: T.Struct): T.Struct;
	BEGIN
		IF (t # NIL) & (t.form = T.Pointer) THEN t := t.BaseTyp END;
		IF (t # NIL) & (t.comp = rec) THEN RETURN t END;
		RETURN NIL
	END RecordType;

	PROCEDURE TypeExport (scope: T.Object; t: T.Struct): T.Object;
		VAR result: T.Object;
	BEGIN
		IF scope = NIL THEN RETURN NIL END;
		IF (scope.mode = typ) & (scope.vis # 0) & (RecordType(scope.typ) = t) THEN RETURN scope END;
		result := TypeExport(scope.left, t);
		IF result # NIL THEN RETURN result END;
		RETURN TypeExport(scope.right, t)
	END TypeExport;

	PROCEDURE Tag (t: T.Struct);
		VAR info: TypeInfo; o: T.Object;
	BEGIN
		IF t = NIL THEN Error("missing record type"); RETURN END;
		IF t.mno = 0 THEN
			info := FindType(t);
			IF info = NIL THEN Error("unprepared record type")
			ELSE Put("(&"); Name("cp_tag", info.id); Put(".type)")
			END
		ELSE
			o := TypeExport(T.GlbMod[t.mno].right, t);
			IF (o = NIL) OR ~o.used THEN Error("record type requires a public declaration in its owner")
			ELSE
				Put("((const struct cp_type *(*)(void))cp_slots["); Number(o.adr); Put("])()")
			END
		END
	END Tag;

	PROCEDURE BindRecordImports;
		VAR info: TypeInfo; o: T.Object;
	BEGIN
		info := types;
		WHILE info # NIL DO
			IF (info.typ.comp = rec) & (info.typ.mno # 0) THEN
				o := TypeExport(T.GlbMod[info.typ.mno].right, info.typ);
				IF (o # NIL) & ~o.used THEN o.used := TRUE; o.adr := importCount; INC(importCount) END
			END;
			info := info.next
		END
	END BindRecordImports;

	PROCEDURE WriteDataAccessors (o: T.Object);
		VAR t: T.Struct;
	BEGIN
		IF o = NIL THEN RETURN END;
		WriteDataAccessors(o.left);
		IF (o.mode = var) & (o.vis # 0) THEN
			Put("static void *"); Name("cp_data", o.adr); Put("(void) { return &");
			Name("v", o.adr); Line("; }")
		ELSIF (o.mode = typ) & (o.vis # 0) THEN
			t := RecordType(o.typ);
			IF t # NIL THEN
				Put("static const struct cp_type *"); Name("cp_record", o.adr);
				Put("(void) { return "); Tag(t); Line("; }")
			END
		END;
		WriteDataAccessors(o.right)
	END WriteDataAccessors;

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
		Open("const BbModule bbcp_module_v2 = {");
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
			IF T.libName = "" THEN
				IF ~DataExport(o) THEN Error("unsupported module export"); RETURN END;
				PrepareType(o.typ); o.adr := Fresh(); INC(exportCount)
			ELSIF ~((o.mode = con) & Scalar(o.typ) OR (o.mode = typ) & BoundaryType(o.typ, TRUE)) THEN
				Error("unsupported foreign module export"); RETURN
			END
		END;
		CASE o.mode OF
		| var, varPar:
			IF ~declare THEN
				PrepareType(o.typ); o.adr := Fresh();
				IF p # NIL THEN
					o.linkadr := current.slots; INC(current.slots);
					IF (o.mode = varPar) & (o.typ.comp = rec) THEN INC(current.slots) END
				END;
				IF (o.typ.comp = openArr) & ((o.mode # varPar) OR ~ParamOf(p, o)) THEN
					Error("open arrays require a reference parameter")
				END
			ELSIF p = NIL THEN (* generated together in WriteGlobals *)
			ELSIF ParamOf(p, o) THEN
				IF (o.mode = var) & (o.typ.comp = rec) THEN
					Indent; CType(o.typ); Put(" "); Name("v", o.adr); EndStatement;
					Indent; Put("__builtin_memcpy(&"); Name("v", o.adr); Put(", ");
					Name("record_in", o.adr); Put(", sizeof("); CType(o.typ);
					Put("))"); EndStatement
				END
			ELSE
				Indent;
				IF p = NIL THEN Put("static ") END;
				CType(o.typ); Put(" "); Name("v", o.adr);
				IF (o.typ.comp = rec) & (o.typ.size = 0) THEN Put(" = {}") ELSE Put(" = {0}") END;
				EndStatement
			END
		| typ:
			IF ~declare & (RecordType(o.typ) # NIL) THEN PrepareType(o.typ) END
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
			Name("v", o.adr); EndStatement;
			IF (o.mode = varPar) & (o.typ.comp = rec) THEN
				Indent; Put("cp_locals["); Number(o.linkadr + 1); Put("] = (void *)");
				Name("tag", o.adr); EndStatement
			END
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
			Indent; Name("v", o.adr); Put(" = ("); CType(o.typ);
			IF (o.typ.comp = rec) & (o.typ.size = 0) THEN Put("){}") ELSE Put("){0}") END;
			EndStatement
		END;
		ResetGlobals(o.right)
	END ResetGlobals;

	PROCEDURE Designator (n: T.Node): BOOLEAN;
	BEGIN
		RETURN (n # NIL) & (n.class IN {nVar, nVarPar, nField, nDeref, nIndex, nGuard})
	END Designator;

	PROCEDURE ^ Expr (n: T.Node): INTEGER;

	PROCEDURE Length (t: T.Struct; base: INTEGER);
	BEGIN
		IF t.comp = arr THEN Number(t.n)
		ELSE Name("a", base); Put("->length")
		END
	END Length;

	PROCEDURE RecordTag (n: T.Node; address: INTEGER);
	BEGIN
		WHILE n.class = nGuard DO n := n.left END;
		IF n.class = nDeref THEN
			Put("cp_record_type("); Name("a", address); Put(")")
		ELSIF n.class = nVarPar THEN
			FrameAt(n.obj.mnolev); Put("->slots["); Number(n.obj.linkadr + 1); Put("]")
		ELSE Tag(n.typ)
		END
	END RecordTag;

	PROCEDURE Address (n: T.Node): INTEGER;
		VAR id, base, index: INTEGER;
	BEGIN
		IF failed THEN RETURN 0 END;
		IF ~Designator(n) THEN Error("expected an addressable designator"); RETURN 0 END;
		base := 0; index := 0;
		CASE n.class OF
		| nField, nIndex, nGuard:
			base := Address(n.left);
			IF n.class = nIndex THEN index := Expr(n.right) END
		| nDeref:
			IF n.subcl # 0 THEN Error("string dereference is unsupported"); RETURN 0 END;
			base := Expr(n.left)
		| nVar, nVarPar:
			IF (n.obj.mnolev < 0) & (~n.obj.used OR Foreign(n.obj) OR ~DataExport(n.obj)) THEN
				Error("unsupported imported variable"); RETURN 0
			END
		END;
		IF failed THEN RETURN 0 END;
		IF (n.class = nGuard) & (n.typ.comp = rec) THEN
			Indent; Put("cp_require_type("); RecordTag(n.left, base); Put(", "); Tag(n.typ);
			Put(")"); EndStatement
		END;
		id := Fresh();
		IF (n.class = nDeref) & (n.typ.comp = openArr) THEN
			Indent; Put("struct cp_array "); Name("heap_view", id); Put(" = cp_heap_array_view("); Temp(base); Put(")"); EndStatement;
			Indent; Put("struct cp_array *"); Name("a", id); Put(" = &"); Name("heap_view", id); EndStatement;
			RETURN id
		END;
		Indent; CType(n.typ); Put(" *"); Name("a", id); Put(" = ");
		CASE n.class OF
		| nVar, nVarPar:
			IF n.obj.mnolev < 0 THEN
				Put("((void *(*)(void))cp_slots["); Number(n.obj.adr); Put("])()")
			ELSIF (current # NIL) & (n.obj.mnolev > 0) & (n.obj.mnolev <= current.node.obj.mnolev) THEN
				FrameAt(n.obj.mnolev); Put("->slots["); Number(n.obj.linkadr); Put("]")
			ELSE
				IF (n.obj.mode # varPar) OR (n.typ.comp = openArr) THEN Put("&") END;
				Name("v", n.obj.adr)
			END
		| nField:
			Put("("); CType(n.typ); Put(" *)((unsigned char *)"); Name("a", base);
			Put(" + "); Number(n.obj.adr); Put(")")
		| nDeref:
			IF n.typ.comp = arr THEN Put("cp_heap_array_data(") ELSE Put("cp_nonnull(") END;
			Temp(base); Put(")")
		| nGuard:
			IF n.typ.comp # rec THEN Error("pointer guards are values") END;
			Put("(void *)"); Name("a", base)
		| nIndex:
			IF n.left.typ.comp = openArr THEN
				Put("&(("); CType(n.typ); Put(" *)"); Name("a", base); Put("->data)[")
			ELSE
				Put("("); CType(n.typ); Put(" *)((unsigned char *)"); Name("a", base); Put(" + sizeof(");
				CType(n.typ); Put(") * ")
			END;
			Put("cp_index("); Temp(index); Put(", "); Length(n.left.typ, base);
			IF n.left.typ.comp = openArr THEN Put(")]") ELSE Put("))") END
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

	PROCEDURE CopyRecordArgument (n: T.Node; t: T.Struct): INTEGER;
		VAR address, id: INTEGER;
	BEGIN
		address := Address(n); id := Fresh();
		Indent; CType(t); Put(" "); Name("record_arg", id); EndStatement;
		Indent; Put("__builtin_memcpy(&"); Name("record_arg", id); Put(", "); Name("a", address);
		Put(", sizeof("); CType(t); Put("))"); EndStatement;
		RETURN id
	END CopyRecordArgument;

	PROCEDURE MethodName (p: T.Object; receiver: T.Node; value: INTEGER; super: BOOLEAN);
		VAR t: T.Struct;
	BEGIN
		Put("(("); CType(p.typ); Put(" (*)("); Parameters(p.link, FALSE);
		Put("))cp_lookup_method(");
		IF super THEN
			t := RecordType(p.link.typ);
			IF (t = NIL) OR (t.BaseTyp = NIL) THEN Error("missing base receiver type")
			ELSE Tag(t.BaseTyp)
			END
		ELSIF p.link.typ.form = T.Pointer THEN
			Put("cp_record_type("); Temp(value); Put(")")
		ELSE RecordTag(receiver, value)
		END;
		Put(", "); Number(p.num); Put("))")
	END MethodName;

	PROCEDURE Call (n: T.Node; id: INTEGER);
		VAR p, f, formal: T.Object; a: T.Node; values: Args; i, v, callee: INTEGER;
	BEGIN
		p := NIL; callee := 0;
		IF n.left = NIL THEN Error("missing call designator"); RETURN END;
		IF n.left.class = nProc THEN
			p := n.left.obj;
			IF (p = NIL) OR ~(p.mode IN {localProc, exportedProc, method})
					OR (p.mode # method) & (p.mnolev < 0) & (~moduleMode OR ~p.used) THEN
				Error("expected a supported procedure"); RETURN
			END;
			formal := p.link
		ELSIF n.left.typ.form = T.ProcTyp THEN
			callee := Expr(n.left); formal := n.left.typ.link;
			Indent; Put("if (!"); Temp(callee); Put(") cp_trap(203)"); EndStatement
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
				IF Designator(a) & ((T.EqualType(a.typ, f.typ)) OR (f.typ.comp = rec) & T.Extends(a.typ, f.typ)) THEN
					values[i] := Address(a)
				ELSIF f.vis = inPar THEN
					v := ValueFor(a, f.typ); values[i] := Fresh();
					Indent; CType(f.typ); Put(" "); Name("in", values[i]); Put(" = "); Narrow(f.typ, v); EndStatement;
					Indent; CType(f.typ); Put(" *"); Name("a", values[i]); Put(" = &"); Name("in", values[i]); EndStatement
				ELSE Error("unsupported reference argument"); RETURN
				END
			ELSIF f.typ.comp = rec THEN values[i] := CopyRecordArgument(a, f.typ)
			ELSE values[i] := ValueFor(a, f.typ)
			END;
			INC(i); f := f.link; a := a.link
		END;
		IF id = 0 THEN Indent ELSE TempDecl(id, n.typ) END;
		IF p = NIL THEN Temp(callee)
		ELSIF p.mode = method THEN MethodName(p, n.right, values[0], n.left.subcl = 1)
		ELSE ProcedureName(p)
		END;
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
				Name("a", values[i]);
				IF f.typ.comp = rec THEN Put(", "); RecordTag(a, values[i]) END
			ELSIF f.typ.comp = rec THEN Put("&"); Name("record_arg", values[i])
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
			Put("cp_in("); Temp(l); Put(", "); Temp(r); Put(")"); EndStatement; RETURN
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

	PROCEDURE TypeTest (n: T.Node; target: T.Struct; id: INTEGER);
		VAR value: INTEGER;
	BEGIN
		IF n.typ.form = T.Pointer THEN
			IF n.typ.untagged OR (RecordType(n.typ) = NIL) THEN Error("type tests require a tagged record pointer"); RETURN END;
			value := Expr(n);
			TempDecl(id, T.booltyp); Put("cp_is(cp_record_type("); Temp(value); Put("), ")
		ELSE
			value := Address(n);
			TempDecl(id, T.booltyp); Put("cp_is("); RecordTag(n, value); Put(", ")
		END;
		Tag(RecordType(target)); Put(")"); EndStatement
	END TypeTest;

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
		| nGuard:
			IF n.typ.form = T.Pointer THEN
				IF n.left.typ.untagged OR (RecordType(n.left.typ) = NIL) THEN
					Error("type guards require a tagged record pointer"); RETURN 0
				END;
				value := Expr(n.left);
				Indent; Put("cp_require_type(cp_record_type("); Temp(value); Put("), ");
				Tag(RecordType(n.typ)); Put(")"); EndStatement;
				TempDecl(id, n.typ); Temp(value); EndStatement
			ELSE ReadDesignator(n, id)
			END
		| nCall: Call(n, id)
		| nDy: Dyadic(n, id)
		| nRange:
			value := Expr(n.left); high := Expr(n.right);
			TempDecl(id, n.typ); Put("cp_range("); Temp(value); Put(", "); Temp(high); Put(")"); EndStatement
		| nMon:
			IF n.subcl = is THEN TypeTest(n.left, n.obj.typ, id); RETURN id END;
			IF n.subcl = adr THEN
				IF n.left.class = nProc THEN
					IF (n.left.obj.mnolev > 0) OR ~(n.left.obj.mode IN {localProc, exportedProc}) THEN
						Error("SYSTEM.ADR requires a noncapturing procedure"); RETURN 0
					END;
					TempDecl(id, n.typ); Put("(long long)(__UINTPTR_TYPE__)(");
					ProcedureName(n.left.obj); Put(")"); EndStatement; RETURN id
				END;
				value := Address(n.left)
			ELSE value := Expr(n.left)
			END;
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

	PROCEDURE IfParts (branch, otherwise: T.Node; exit: INTEGER; trap: BOOLEAN);
		VAR value: INTEGER;
	BEGIN
		IF branch = NIL THEN
			IF trap THEN Line("cp_trap(129);") ELSE Statements(otherwise, exit) END
		ELSE
			value := Expr(branch.left);
			Indent; Put("if ("); Temp(value); Put(") {"); out.WriteLn; INC(indentation);
			Statements(branch.right, exit); End;
			IF (branch.link # NIL) OR (otherwise # NIL) OR trap THEN
				Open("else {"); IfParts(branch.link, otherwise, exit, trap); End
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
		ELSE Line("cp_trap(130);")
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

	PROCEDURE SystemPut (n: T.Node);
		VAR address, value, storage: INTEGER; t: T.Struct;
	BEGIN
		address := Expr(n.left); value := Expr(n.right); storage := Fresh(); t := n.right.typ;
		IF ~Scalar(t) THEN Error("SYSTEM.PUT requires a scalar value"); RETURN END;
		Indent; CType(t); Put(" "); Name("stored", storage); Put(" = ");
		Narrow(t, value); EndStatement;
		Indent; Put("__builtin_memcpy((void *)(__UINTPTR_TYPE__)"); Temp(address); Put(", &");
		Name("stored", storage); Put(", sizeof("); CType(t); Put("))"); EndStatement
	END SystemPut;

	PROCEDURE ElementTag (t: T.Struct);
	BEGIN
		IF t.comp = rec THEN Tag(t)
		ELSIF Scalar(t) OR (t.form IN {T.Pointer, T.ProcTyp}) THEN
			Put("cp_element_type("); Number(t.size); Put(", ");
			IF (t.form = T.Pointer) & ~t.untagged THEN Put("1") ELSE Put("0") END;
			Put(")")
		ELSE Error("unsupported array element type") END
	END ElementTag;

	PROCEDURE Assignment (n: T.Node);
		VAR value, label, address, count: INTEGER; t, element: T.Struct;
	BEGIN
		IF n.subcl = put THEN SystemPut(n); RETURN END;
		address := Address(n.left); t := n.left.typ;
		IF n.subcl = T.newfn THEN
			IF (t.form # T.Pointer) OR (t.BaseTyp = NIL) OR t.untagged THEN
				Error("NEW requires a supported tagged pointer")
			ELSIF t.BaseTyp.comp = openArr THEN
				IF (n.right = NIL) OR (n.right.link # NIL) THEN Error("expected one array length")
				ELSE
					element := t.BaseTyp.BaseTyp;
					(* Kernel.NewArr puts one-dimensional data at payload+28,
					   so C pointer dereferences require an explicit alignment policy. *)
					IF (element.form IN {T.Int64, T.Real64, T.Pointer, T.ProcTyp}) OR
						(element.comp = rec) & (element.align > 4) OR (element.comp = arr) THEN
						Error("canonical open-array heap data requires unaligned access support"); RETURN
					END;
					value := Expr(n.right);
					Indent; ReadAddress(address); Put(" = cp_new_array("); ElementTag(element);
					Put(", "); Temp(value); Put(", 1)"); EndStatement
				END
			ELSIF t.BaseTyp.comp = rec THEN
				Indent; ReadAddress(address); Put(" = cp_new_record(sizeof(");
				CType(t.BaseTyp); Put("), "); Tag(t.BaseTyp); Put(")"); EndStatement
			ELSIF t.BaseTyp.comp = arr THEN
				element := t.BaseTyp; count := 1;
				WHILE element.comp = arr DO
					IF count > MAX(INTEGER) DIV element.n THEN Error("array too large"); RETURN END;
					count := count * element.n; element := element.BaseTyp
				END;
				Indent; ReadAddress(address); Put(" = cp_new_array("); ElementTag(element);
				Put(", "); Number(count); Put(", 0)"); EndStatement
			ELSE Error("unsupported allocation type")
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
		ELSIF (n.subcl = T.assign) & (t.comp IN {rec, arr}) THEN
			IF ~T.EqualType(t, n.right.typ) OR ~Designator(n.right) THEN
				Error("aggregate assignment requires matching designators")
			ELSE
				value := Address(n.right);
				Indent; Put("__builtin_memmove("); Name("a", address); Put(", "); Name("a", value);
				Put(", sizeof("); CType(t); Put("))"); EndStatement
			END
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
	END Assignment;

	PROCEDURE Statements (n: T.Node; exit: INTEGER);
		VAR value, label: INTEGER;
	BEGIN
		WHILE (n # NIL) & ~failed DO
			CASE n.class OF
			| nInitType:
				(* The module initializer registers type descriptors before running the body. *)
			| nAssign: Assignment(n)
			| nCall: Call(n, 0)
			| nIf: IfParts(n.left, n.right, exit, FALSE)
			| nWith: IfParts(n.left, n.right, exit, n.subcl = 0)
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
			| nTrap:
				Indent; Put("cp_trap("); Number(n.right.conval.intval); Put(")"); EndStatement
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
		Line("#ifdef BBCP_USE_KERNEL_TRAPS");
		Line("extern _Noreturn void bbcp_kernel_raise(int, long long);");
		Line("#define cp_trap(code) bbcp_kernel_raise((code), 0)");
		Line("#else");
		Line("#define cp_trap(code) __builtin_trap()");
		Line("#endif");
		Line("struct cp_frame { struct cp_frame *parent; void **slots; };");
		Line("struct cp_array { void *data; long long length; };");
		Line("typedef void (*cp_method)(void);");
		Line("/* 64-bit Kernel.Module and Kernel.Type prefix; pointer maps follow the prefix. */");
		Line("struct cp_module {");
		Line("    struct cp_module *next; unsigned opts; int refcnt;");
		Line("    signed char compTime[6], loadTime[6]; int ext, pad0;");
		Line("    cp_method term; int nofimps, nofptrs, csize, dsize, rsize, pad1;");
		Line("    long long code, data, refs, procBase, varBase;");
		Line("    const unsigned char *names; const int *ptrs; struct cp_module **imports;");
		Line("    void *export; unsigned char name[256];");
		Line("};");
		Line("struct cp_owner { struct cp_module module; int records_live; };");
		Line("struct cp_type {");
		Line("    int size, pad0; struct cp_module *mod; unsigned id, pad1;");
		Line("    const struct cp_type *base[16]; const void *fields;");
		Line("};");
		Line('_Static_assert(sizeof(void *) == 8 && sizeof(struct cp_type) == 160, "Kernel.Type prefix");');
		Line('_Static_assert(__builtin_offsetof(struct cp_type, base) == 24 && __builtin_offsetof(struct cp_type, fields) == 152, "Kernel.Type offsets");');
		Line('_Static_assert(__builtin_offsetof(struct cp_module, names) == 112 && __builtin_offsetof(struct cp_module, name) == 144, "Kernel.Module offsets");');
		Line("CP_INLINE const struct cp_type *cp_record_type(const void *p) {");
		Line("    __UINTPTR_TYPE__ tag = 0;");
		Line("    if (p) __builtin_memcpy(&tag, (const unsigned char *)p - 8, 8);");
		Line("    return (const struct cp_type *)(tag & ~(__UINTPTR_TYPE__)3);");
		Line("}");
		Line("CP_INLINE int cp_is(const struct cp_type *type, const struct cp_type *target) {");
		Line("    unsigned level = (target->id >> 4) & 15;");
		Line("    return type && ((type->id >> 4) & 15) >= level && type->base[level] == target;");
		Line("}");
		Line("CP_INLINE cp_method cp_method_at(const struct cp_type *type, unsigned slot) {");
		Line("    cp_method result; __builtin_memcpy(&result, (const unsigned char *)type - 8 * (slot + 1), 8);");
		Line("    return result;");
		Line("}");
		Line("CP_INLINE cp_method cp_lookup_method(const struct cp_type *type, unsigned slot) {");
		Line("    if (!type) cp_trap(203);");
		Line("    cp_method result = cp_method_at(type, slot);");
		Line("    if (!result) cp_trap(202);");
		Line("    return result;");
		Line("}");
		Line("CP_INLINE void cp_require_type(const struct cp_type *type, const struct cp_type *target) {");
		Line("    if (!cp_is(type, target)) cp_trap(132);");
		Line("}");
		Line("#ifdef __APPLE__");
		Line('#define CP_C_SYMBOL "_"');
		Line("#else");
		Line('#define CP_C_SYMBOL ""');
		Line("#endif");
		Line("CP_INLINE long long cp_add(long long a, long long b) {");
		Line("    long long r;");
		Line("    if (__builtin_add_overflow(a, b, &r)) cp_trap(138);");
		Line("    return r;");
		Line("}");
		Line("CP_INLINE long long cp_sub(long long a, long long b) {");
		Line("    long long r;");
		Line("    if (__builtin_sub_overflow(a, b, &r)) cp_trap(138);");
		Line("    return r;");
		Line("}");
		Line("CP_INLINE long long cp_mul(long long a, long long b) {");
		Line("    long long r;");
		Line("    if (__builtin_mul_overflow(a, b, &r)) cp_trap(138);");
		Line("    return r;");
		Line("}");
		Line("CP_INLINE long long cp_abs(long long a) { return a < 0 ? cp_sub(0, a) : a; }");
		Line("CP_INLINE void cp_check_divisor(long long a, long long b) {");
		Line("    if (!b) cp_trap(139);");
		Line("    if (a == -__LONG_LONG_MAX__ - 1 && b == -1) cp_trap(138);");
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
		Line("    if (a < -bound || a >= bound) cp_trap(134);");
		Line("    return a;");
		Line("}");
		Line("CP_INLINE unsigned cp_char(long long n, unsigned max) {");
		Line("    if (n < 0 || (unsigned long long)n > max) cp_trap(134);");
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
		Line("    if (!(x >= -0x1p63 && x < 0x1p63)) cp_trap(134);");
		Line("    long long n = (long long)x;");
		Line("    return n - ((double)n > x);");
		Line("}");
		Line("extern void *calloc(__SIZE_TYPE__, __SIZE_TYPE__);");
		Line("#ifdef BBCP_USE_BOEHM_GC");
		Line("extern void *GC_malloc(__SIZE_TYPE__);");
		Line("#endif");
		Line("CP_INLINE void *cp_nonnull(void *p) { if (!p) cp_trap(203); return p; }");
		Line("CP_INLINE long long cp_index(long long i, long long length) {");
		Line("    if (i < 0 || i >= length) cp_trap(135);");
		Line("    return i;");
		Line("}");
		Line("CP_INLINE void *cp_allocate(long long n, __SIZE_TYPE__ size) {");
		Line("    if (n <= 0 || !size || (__SIZE_TYPE__)n > (__SIZE_TYPE__)-1 / size) cp_trap(134);");
		Line("    __SIZE_TYPE__ count = (__SIZE_TYPE__)n;");
		Line("#ifdef BBCP_USE_BOEHM_GC");
		Line("    return cp_nonnull(GC_malloc(count * size));");
		Line("#else");
		Line("    return cp_nonnull(calloc(count, size));");
		Line("#endif");
		Line("}");
		Line("/* Bootstrap allocation uses the original block bytes, not the original collector yet. */");
		Line("CP_INLINE void *cp_new_record(__SIZE_TYPE__ size, const struct cp_type *type) {");
		Line("    if (size != (__SIZE_TYPE__)type->size || size > 2147483592u) cp_trap(134);");
		Line("    __SIZE_TYPE__ stride = (size + 23) / 16 * 16;");
		Line("    if (stride < 32) stride = 32;");
		Line("    unsigned char *p = cp_allocate(1, stride + 8);");
		Line("    __builtin_memcpy(p + 8, &type, 8);");
		Line("    ((struct cp_owner *)type->mod)->records_live = 1;");
		Line("    return p + 16;");
		Line("}");
		Line("CP_INLINE void *cp_new_array(const struct cp_type *element, long long count, int dimensions) {");
		Line("    int header = 24 + 4 * dimensions;");
		Line("    if (count < 0 || element->size <= 0 || count > (2147483592 - header) / element->size) cp_trap(134);");
		Line("    __SIZE_TYPE__ size = header + count * element->size;");
		Line("    __SIZE_TYPE__ stride = (size + 23) / 16 * 16;");
		Line("    if (stride < 32) stride = 32;");
		Line("    unsigned char *p = (unsigned char *)cp_allocate(1, stride + 8) + 16;");
		Line("    __UINTPTR_TYPE__ tag = (__UINTPTR_TYPE__)element | 2;");
		Line("    void *first = p + header, *last = (void *)((__UINTPTR_TYPE__)p + size - element->size);");
		Line("    __builtin_memcpy(p - 8, &tag, 8);");
		Line("    __builtin_memcpy(p, &last, 8);");
		Line("    __builtin_memcpy(p + 16, &first, 8);");
		Line("    if (dimensions) { int length = (int)count; __builtin_memcpy(p + 24, &length, 4); }");
		Line("    ((struct cp_owner *)element->mod)->records_live = 1;");
		Line("    return p;");
		Line("}");
		Line("CP_INLINE void *cp_heap_array_data(void *p) {");
		Line("    void *data; __builtin_memcpy(&data, (unsigned char *)cp_nonnull(p) + 16, 8); return data;");
		Line("}");
		Line("CP_INLINE struct cp_array cp_heap_array_view(void *p) {");
		Line("    int length; void *data = cp_heap_array_data(p);");
		Line("    __builtin_memcpy(&length, (unsigned char *)p + 24, 4);");
		Line("    return (struct cp_array){ data, length };");
		Line("}");
		Line("CP_INLINE long long cp_ash(long long n, long long shift) {");
		Line("    if (shift <= -63) return n < 0 ? -1 : 0;");
		Line("    if (shift < 0) return cp_div(n, 1ll << -shift);");
		Line("    if (!n) return 0;");
		Line("    if (shift == 63 && n == -1) return -__LONG_LONG_MAX__ - 1;");
		Line("    if (shift >= 63) cp_trap(138);");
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
		Line("    cp_trap(202);");
		Line("}");
		Line("CP_INLINE int cp_in(long long bit, unsigned set) {");
		Line("    return bit >= 0 && bit < 32 && ((set >> bit) & 1u) != 0;");
		Line("}");
		Line("CP_INLINE unsigned cp_bit(long long bit) {");
		Line("    if (bit < 0 || bit >= 32) cp_trap(134);");
		Line("    return 1u << bit;");
		Line("}");
		Line("CP_INLINE unsigned cp_range(long long low, long long high) {");
		Line("    unsigned l = cp_bit(low), h = cp_bit(high);");
		Line("    if (low > high) cp_trap(134);");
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
				IF (p = NIL) OR ~(p.mode IN {localProc, exportedProc, method}) OR (p.sysflag # 0) & ((p.sysflag # ccall) OR (p.mnolev # 0)) THEN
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
			IF p.typ.form # T.NoTyp THEN Line("cp_trap(131);") END;
			End; info := info.next
		END;
		current := NIL
	END WriteProcedures;

	PROCEDURE NumberMethodTree (m: T.Object; t: T.Struct);
		VAR inherited: T.Object;
	BEGIN
		IF m = NIL THEN RETURN END;
		NumberMethodTree(m.left, t);
		IF m.mode = method THEN
			T.FindBaseField(m.name^, t, inherited);
			IF (inherited # NIL) & (inherited.mode = method) THEN m.num := inherited.num
			ELSE m.num := t.n; INC(t.n)
			END
		END;
		NumberMethodTree(m.right, t)
	END NumberMethodTree;

	PROCEDURE NumberMethods (t: T.Struct);
	BEGIN
		IF (t = NIL) OR (t.comp # rec) OR (t.mno # 0) OR (t.n >= 0) THEN RETURN END;
		NumberMethods(t.BaseTyp);
		IF t.BaseTyp = NIL THEN t.n := 1 ELSE t.n := t.BaseTyp.n END;
		NumberMethodTree(t.link, t)
	END NumberMethods;

	(* The map offsets are those emitted by DevCPE.FindPtrs, including
	   opaque imported pointer fields and nested fixed arrays. *)
	PROCEDURE EmitPointerOffset (offset: INTEGER);
	BEGIN
		IF rootId # 0 THEN
			Put("__builtin_offsetof(struct cp_globals, "); Name("v", rootId); Put(") + ")
		END;
		Number(offset); Put(", ")
	END EmitPointerOffset;

	PROCEDURE PointerMap (t: T.Struct; offset: INTEGER; emit: BOOLEAN; VAR count: INTEGER);
		VAR f: T.Object; i, previous: INTEGER;
	BEGIN
		IF t = NIL THEN RETURN END;
		IF (t.form = T.Pointer) & ~t.untagged THEN
			IF emit THEN EmitPointerOffset(offset) END; INC(count)
		ELSIF t.comp = rec THEN
			PointerMap(t.BaseTyp, offset, emit, count);
			f := t.link;
			WHILE (f # NIL) & (f.mode = field) DO
				IF f.name^ = DevCPM.HdPtrName THEN
					IF emit THEN EmitPointerOffset(offset + f.adr) END; INC(count)
				ELSE PointerMap(f.typ, offset + f.adr, emit, count)
				END;
				f := f.link
			END
		ELSIF t.comp = arr THEN
			previous := count; PointerMap(t.BaseTyp, offset, emit, count);
			IF count # previous THEN
				FOR i := 1 TO t.n - 1 DO PointerMap(t.BaseTyp, offset + i * t.BaseTyp.size, emit, count) END
			END
		END
	END PointerMap;

	PROCEDURE GlobalFields (o: T.Object; macros: BOOLEAN);
	BEGIN
		IF o = NIL THEN RETURN END;
		GlobalFields(o.left, macros);
		IF o.mode = var THEN
			IF macros THEN
				Put("#define "); Name("v", o.adr); Put(" cp_global_storage."); Name("v", o.adr); out.WriteLn
			ELSE
				Indent; CType(o.typ); Put(" "); Name("v", o.adr); EndStatement
			END
		END;
		GlobalFields(o.right, macros)
	END GlobalFields;

	PROCEDURE GlobalPointers (o: T.Object; VAR count: INTEGER);
	BEGIN
		IF o = NIL THEN RETURN END;
		GlobalPointers(o.left, count);
		IF o.mode = var THEN
			rootId := o.adr; PointerMap(o.typ, 0, TRUE, count); rootId := 0
		END;
		GlobalPointers(o.right, count)
	END GlobalPointers;

	PROCEDURE WriteGlobals;
		VAR count: INTEGER;
	BEGIN
		Open("struct cp_globals {"); Line("unsigned char reserved;");
		GlobalFields(T.topScope.right, FALSE); DEC(indentation); Line("};");
		Line("static struct cp_globals cp_global_storage __attribute__((unused));");
		Put("static const int cp_global_ptrs[] = { ");
		count := 0; GlobalPointers(T.topScope.right, count); Line("-1 };");
		Line("CP_INLINE void cp_init_globals(void) {");
		Line("    cp_owner.module.varBase = (long long)(__UINTPTR_TYPE__)&cp_global_storage;");
		Line("    cp_owner.module.ptrs = cp_global_ptrs;");
		Put("    cp_owner.module.nofptrs = "); Number(count); EndStatement;
		Line("}");
		GlobalFields(T.topScope.right, TRUE)
	END WriteGlobals;

	PROCEDURE WriteOwner;
		VAR info: TypeInfo; i, offset: INTEGER; t: T.Struct;
	BEGIN
		Line("static const unsigned char cp_type_names[] = {0,");
		offset := 1; info := types;
		WHILE info # NIL DO
			t := info.typ;
			IF (t.comp = rec) & (t.mno = 0) & (t.strobj # NIL) & (t.strobj.name # NIL) THEN
				IF t.strobj.name[0] # 0X THEN
					info.nameIndex := offset; i := 0; Indent;
					WHILE t.strobj.name[i] # 0X DO
						Number(ORD(t.strobj.name[i])); Put(", "); INC(i); INC(offset)
					END;
					Put("0,"); out.WriteLn; INC(offset)
				END
			END;
			info := info.next
		END;
		Line("};");
		Put("static struct cp_owner cp_owner __attribute__((unused)) = { .module = { .names = cp_type_names, .name = ");
		Quoted(T.SelfName); Line(" } };");
		Line("struct cp_element { __UINTPTR_TYPE__ marker; cp_method finalizer; struct cp_type type; int ptrs[3]; };");
		Line("#define CP_ELEMENT(sz) { ~(__UINTPTR_TYPE__)0, 0, { sz, 0, &cp_owner.module, 1, 0, {0}, 0 }, {-4,-1,0} }");
		Line("static struct cp_element cp_elements[] __attribute__((unused)) = {");
		Line("    CP_ELEMENT(1), CP_ELEMENT(2), CP_ELEMENT(4), CP_ELEMENT(8),");
		Line("    { ~(__UINTPTR_TYPE__)0, 0, {8, 0, &cp_owner.module, 1, 0, {0}, 0}, {0,-8,-1} }");
		Line("};");
		Line('_Static_assert(__builtin_offsetof(struct cp_element, ptrs) - __builtin_offsetof(struct cp_element, type) == 160, "array element descriptor map");');
		Line("#undef CP_ELEMENT");
		Line("CP_INLINE const struct cp_type *cp_element_type(int size, int pointer) {");
		Line("    unsigned i = pointer ? 4 : size == 1 ? 0 : size == 2 ? 1 : size == 4 ? 2 : size == 8 ? 3 : 5;");
		Line("    if (i >= 5) cp_trap(134);");
		Line("    return &cp_elements[i].type;");
		Line("}");
	END WriteOwner;

	PROCEDURE WriteTags (initialize: BOOLEAN);
		VAR info: TypeInfo; t, base: T.Struct; count, attr, i, level, levels: INTEGER; p: ProcInfo; m: T.Object;
	BEGIN
		IF initialize THEN levels := 15 ELSE levels := 0 END;
		FOR level := 0 TO levels DO
		info := types;
		WHILE info # NIL DO
			t := info.typ;
			IF (t.comp = rec) & (t.mno = 0) & (~initialize OR (t.extlev = level)) THEN
				IF ~initialize THEN
					count := 0; PointerMap(t, 0, FALSE, count);
					Put("static struct { __UINTPTR_TYPE__ marker; cp_method methods["); Number(t.n);
					Put("]; struct cp_type type; int ptrs["); Number(count + 2); Put("]; } ");
					Name("cp_tag", info.id); Put(" __attribute__((unused)) = { .marker = ~(__UINTPTR_TYPE__)0, .type = { .size = ");
					Number(t.size); Put(", .mod = &cp_owner.module, .id = ");
					attr := 0;
					IF t.attribute = T.extAttr THEN attr := 1
					ELSIF t.attribute = T.limAttr THEN attr := 2
					ELSIF t.attribute = T.absAttr THEN attr := 3 END;
					Number(info.nameIndex * 256 + t.extlev * 16 + attr * 4 + 1);
					Put(" }, .ptrs = { "); count := 0; PointerMap(t, 0, TRUE, count);
					Number(-(4 * count + 4)); Put(", -1 } };"); out.WriteLn;
					Put('_Static_assert(__builtin_offsetof(__typeof__('); Name("cp_tag", info.id); Put('), ptrs) - __builtin_offsetof(__typeof__(');
					Name("cp_tag", info.id); Put('), type) == 160, "Kernel.Type map")'); EndStatement;
				ELSE
					(* Entire inheritance chain, in the same order as Kernel.Type.base. *)
					base := t; i := t.extlev;
					WHILE (base # NIL) & (i >= 0) DO
						Indent; Name("cp_tag", info.id); Put(".type.base["); Number(i); Put("] = "); Tag(base); EndStatement;
						base := base.BaseTyp; DEC(i)
					END;
					IF t.BaseTyp # NIL THEN
						FOR i := 0 TO t.BaseTyp.n - 1 DO
							Indent; Name("cp_tag", info.id); Put(".methods["); Number(t.n - 1 - i); Put("] = cp_method_at(");
							Tag(t.BaseTyp); Put(", "); Number(i); Put(")"); EndStatement
						END
					END;
					p := procedures;
					WHILE p # NIL DO
						m := p.node.obj;
						IF (m.mode = method) & (RecordType(m.link.typ) = t) THEN
							Indent; Name("cp_tag", info.id); Put(".methods["); Number(t.n - 1 - m.num);
							Put("] = (cp_method)"); Name("p", m.adr); EndStatement
						END;
						p := p.next
					END
				END
			END;
			info := info.next
		END
		END
	END WriteTags;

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
		BindRecordImports;
		info := types;
		WHILE (info # NIL) & ~failed DO NumberMethods(info.typ); info := info.next END;
		IF failed THEN RETURN END;
		IF ~moduleMode & ((entry = NIL) OR (entry.mode # exportedProc) OR (entry.vis = 0) OR (entry.link # NIL)
				OR (entry.typ.form # T.Int32)) THEN
			Error("expected PROCEDURE Main* (): INTEGER"); RETURN
		END;

		Runtime;
		WriteOwner;
		IF moduleMode THEN
			Line('__attribute__((visibility("default")))');
			Line("int bbcp_module_records_live_v2(void) { return cp_owner.records_live; }")
		END;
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
		WriteGlobals;
		WriteTags(FALSE);
		IF moduleMode THEN
			Line("static void __attribute__((unused)) cp_type_marker(void) {}");
			WriteDataAccessors(T.topScope.right)
		END;
		WriteProcedures;
		Open("static void cp_init(void) {");
		Line("cp_init_globals();");
		Line("for (unsigned i = 0; i < 5; ++i) cp_elements[i].type.base[0] = &cp_elements[i].type;");
		WriteTags(TRUE);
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
			importCount := 0; exportCount := 0; dependencyCount := 0; rootId := 0; types := NIL;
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
