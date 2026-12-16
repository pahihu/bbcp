MODULE SqlMemTable;
(**
	Result table that is held completely in memory: the common part of the Darwin SQL drivers
	(SqlSqlite, SqlOdbc). A driver fills it cell by cell and hands it to SqlDB; the table
	implements the SqlDrivers.Table reading and conversion rules:
	numbers are converted between integer, real and decimal text (event "converted"),
	overflow and unparsable text report "overflow" / "incompatible"; SQL NULL reads as 0, "" or
	an empty blob without an event; dates accept YYYY-MM-DD and YYYY/MM/DD (as written by
	SqlDB), times HH:MM:SS, currencies a decimal text that keeps its own scale.
**)

	IMPORT SYSTEM, Dates, Dialog, Strings, Utf, SqlDrivers;

	CONST
		converted = 1; truncated = 2; overflow = 3; incompatible = 4;
		kNull* = 0; kInt* = 1; kReal* = 2; kText* = 3; kBlob* = 4;

	TYPE
		Cell = RECORD
			kind: INTEGER;
			i: LONGINT;
			r: REAL;
			s: SqlDrivers.String;	(* text, 0X terminated *)
			b: POINTER TO ARRAY OF BYTE;
			blen: INTEGER
		END;

		Cells = POINTER TO ARRAY OF Cell;

		Table* = POINTER TO RECORD (SqlDrivers.Table)
			rows-, cols-: INTEGER;
			cells: Cells;	(* row-major *)
			names, types: POINTER TO ARRAY OF SqlDrivers.String
		END;

	PROCEDURE FromC* (p: SYSTEM.ADDRESS; n: INTEGER; OUT s: SqlDrivers.String);
		(* UTF-8 text at p (n bytes, or n < 0: up to the 0 byte) as UTF-16 string *)
		VAR b: POINTER TO ARRAY OF SHORTCHAR; i, res: INTEGER; x: BYTE;
	BEGIN
		IF p = 0 THEN NEW(s, 1); s[0] := 0X; RETURN END;
		IF n < 0 THEN n := 0; REPEAT SYSTEM.GET(p + n, x); IF x # 0 THEN INC(n) END UNTIL x = 0 END;
		NEW(b, n + 1);
		FOR i := 0 TO n - 1 DO SYSTEM.GET(p + i, x); b[i] := SHORT(CHR(x MOD 256)) END;
		b[n] := 0X;
		NEW(s, n + 1);
		Utf.Utf8ToString(b^, s^, res);
		IF res > 1 THEN s[0] := 0X END
	END FromC;

	PROCEDURE ToUtf8* (IN s: ARRAY OF CHAR; OUT b: POINTER TO ARRAY OF SHORTCHAR);
		VAR res, n: INTEGER;
	BEGIN
		n := LEN(s$);
		NEW(b, 3 * n + 4);
		Utf.StringToUtf8(s, b^, res)
	END ToUtf8;

	(* filling *)

	PROCEDURE New* (d: SqlDrivers.Driver; columns: INTEGER): Table;
		VAR t: Table; i: INTEGER;
	BEGIN
		ASSERT(columns > 0, 20);
		NEW(t); t.Init(d); t.cols := columns; t.rows := 0;
		NEW(t.names, columns); NEW(t.types, columns);
		FOR i := 0 TO columns - 1 DO NEW(t.names[i], 1); t.names[i][0] := 0X; NEW(t.types[i], 1); t.types[i][0] := 0X END;
		NEW(t.cells, 16 * columns);
		RETURN t
	END New;

	PROCEDURE (t: Table) SetColumn* (column: INTEGER; IN name, type: ARRAY OF CHAR), NEW;
	BEGIN
		ASSERT((column >= 0) & (column < t.cols), 20);
		NEW(t.names[column], LEN(name$) + 1); t.names[column]^ := name$;
		NEW(t.types[column], LEN(type$) + 1); t.types[column]^ := type$
	END SetColumn;

	PROCEDURE (t: Table) SetColumnUtf8* (column: INTEGER; name, type: SqlDrivers.String), NEW;
	BEGIN
		ASSERT((column >= 0) & (column < t.cols), 20);
		t.names[column] := name; t.types[column] := type
	END SetColumnUtf8;

	PROCEDURE (t: Table) AddRow* (): INTEGER, NEW;
		(* appends a row of NULLs, returns its index *)
		VAR bigger: Cells; i, n: INTEGER;
	BEGIN
		n := t.rows * t.cols;
		IF n + t.cols > LEN(t.cells^) THEN
			NEW(bigger, 2 * LEN(t.cells^));
			FOR i := 0 TO n - 1 DO bigger[i] := t.cells[i] END;
			t.cells := bigger
		END;
		FOR i := n TO n + t.cols - 1 DO t.cells[i].kind := kNull; t.cells[i].s := NIL; t.cells[i].b := NIL END;
		INC(t.rows);
		RETURN t.rows - 1
	END AddRow;

	PROCEDURE (t: Table) SetInt* (row, column: INTEGER; x: LONGINT), NEW;
		VAR k: INTEGER;
	BEGIN
		k := row * t.cols + column; t.cells[k].kind := kInt; t.cells[k].i := x
	END SetInt;

	PROCEDURE (t: Table) SetReal* (row, column: INTEGER; x: REAL), NEW;
		VAR k: INTEGER;
	BEGIN
		k := row * t.cols + column; t.cells[k].kind := kReal; t.cells[k].r := x
	END SetReal;

	PROCEDURE (t: Table) SetText* (row, column: INTEGER; s: SqlDrivers.String), NEW;
		VAR k: INTEGER;
	BEGIN
		k := row * t.cols + column; t.cells[k].kind := kText; t.cells[k].s := s
	END SetText;

	PROCEDURE (t: Table) SetBlob* (row, column: INTEGER; len: INTEGER; data: POINTER TO ARRAY OF BYTE), NEW;
		VAR k: INTEGER;
	BEGIN
		k := row * t.cols + column; t.cells[k].kind := kBlob; t.cells[k].blen := len; t.cells[k].b := data
	END SetBlob;

	PROCEDURE (t: Table) Kind* (row, column: INTEGER): INTEGER, NEW;
	BEGIN
		RETURN t.cells[row * t.cols + column].kind
	END Kind;

	(* table *)

	PROCEDURE (t: Table) ReadInteger* (row, column: INTEGER; OUT val: INTEGER);
		VAR c: Cell; res: INTEGER; x: LONGINT;
	BEGIN
		ASSERT(row >= 0, 20); ASSERT(row < t.rows, 21); ASSERT(column >= 0, 22); ASSERT(column < t.cols, 23);
		c := t.cells[row * t.cols + column]; val := 0; x := 0;
		CASE c.kind OF
		| kInt: x := c.i
		| kReal:
			IF (c.r >= 9.2E18) OR (c.r <= -9.2E18) THEN t.res := MAX(t.res, overflow); RETURN END;
			x := ENTIER(c.r); t.res := MAX(t.res, converted)
		| kText: Strings.StringToLInt(c.s^, x, res);
			IF res # 0 THEN t.res := MAX(t.res, incompatible); RETURN END;
			t.res := MAX(t.res, converted)
		| kBlob: t.res := MAX(t.res, incompatible); RETURN
		ELSE END;
		IF (x < MIN(INTEGER)) OR (x > MAX(INTEGER)) THEN t.res := MAX(t.res, overflow) ELSE val := SHORT(x) END
	END ReadInteger;

	PROCEDURE (t: Table) ReadLong* (row, column: INTEGER; OUT val: LONGINT);
		VAR c: Cell; res: INTEGER;
	BEGIN
		ASSERT(row >= 0, 20); ASSERT(row < t.rows, 21); ASSERT(column >= 0, 22); ASSERT(column < t.cols, 23);
		c := t.cells[row * t.cols + column]; val := 0;
		CASE c.kind OF
		| kInt: val := c.i
		| kReal:
			IF (c.r >= 9.2E18) OR (c.r <= -9.2E18) THEN t.res := MAX(t.res, overflow) ELSE val := ENTIER(c.r); t.res := MAX(t.res, converted) END
		| kText: Strings.StringToLInt(c.s^, val, res);
			IF res # 0 THEN val := 0; t.res := MAX(t.res, incompatible) ELSE t.res := MAX(t.res, converted) END
		| kBlob: t.res := MAX(t.res, incompatible)
		ELSE END
	END ReadLong;

	PROCEDURE (t: Table) ReadReal* (row, column: INTEGER; OUT val: REAL);
		VAR c: Cell; res: INTEGER;
	BEGIN
		ASSERT(row >= 0, 20); ASSERT(row < t.rows, 21); ASSERT(column >= 0, 22); ASSERT(column < t.cols, 23);
		c := t.cells[row * t.cols + column]; val := 0;
		CASE c.kind OF
		| kInt: val := c.i; t.res := MAX(t.res, converted)
		| kReal: val := c.r
		| kText: Strings.StringToReal(c.s^, val, res);
			IF res # 0 THEN val := 0; t.res := MAX(t.res, incompatible) ELSE t.res := MAX(t.res, converted) END
		| kBlob: t.res := MAX(t.res, incompatible)
		ELSE END
	END ReadReal;

	PROCEDURE Num (IN s: ARRAY OF CHAR; VAR i: INTEGER; n: INTEGER; OUT v: INTEGER): BOOLEAN;
		VAR k: INTEGER;
	BEGIN
		v := 0; k := 0;
		WHILE (k < n) & ("0" <= s[i]) & (s[i] <= "9") DO v := v * 10 + ORD(s[i]) - ORD("0"); INC(i); INC(k) END;
		RETURN k > 0
	END Num;

	PROCEDURE (t: Table) ReadDate* (row, column: INTEGER; OUT val: Dates.Date);
		VAR c: Cell; i: INTEGER; ok: BOOLEAN;
	BEGIN
		ASSERT(row >= 0, 20); ASSERT(row < t.rows, 21); ASSERT(column >= 0, 22); ASSERT(column < t.cols, 23);
		c := t.cells[row * t.cols + column]; val.year := 0; val.month := 0; val.day := 0;
		IF c.kind = kText THEN	(* YYYY-MM-DD or YYYY/MM/DD (as written by SqlDB), optionally followed by a time *)
			i := 0;
			ok := Num(c.s^, i, 4, val.year) & ((c.s[i] = "-") OR (c.s[i] = "/")); IF ok THEN INC(i) END;
			ok := ok & Num(c.s^, i, 2, val.month) & ((c.s[i] = "-") OR (c.s[i] = "/")); IF ok THEN INC(i) END;
			ok := ok & Num(c.s^, i, 2, val.day);
			IF ~ok THEN val.year := 0; val.month := 0; val.day := 0; t.res := MAX(t.res, incompatible) END
		ELSIF c.kind # kNull THEN t.res := MAX(t.res, incompatible)
		END
	END ReadDate;

	PROCEDURE (t: Table) ReadTime* (row, column: INTEGER; OUT val: Dates.Time);
		VAR c: Cell; i: INTEGER; ok: BOOLEAN;
	BEGIN
		ASSERT(row >= 0, 20); ASSERT(row < t.rows, 21); ASSERT(column >= 0, 22); ASSERT(column < t.cols, 23);
		c := t.cells[row * t.cols + column]; val.hour := 0; val.minute := 0; val.second := 0;
		IF c.kind = kText THEN	(* [ date " " ] HH:MM:SS *)
			i := 0; WHILE (c.s[i] # 0X) & (c.s[i] # " ") & (c.s[i] # ":") DO INC(i) END;
			IF c.s[i] = " " THEN INC(i) ELSE i := 0 END;
			ok := Num(c.s^, i, 2, val.hour) & (c.s[i] = ":"); IF ok THEN INC(i) END;
			ok := ok & Num(c.s^, i, 2, val.minute) & (c.s[i] = ":"); IF ok THEN INC(i) END;
			ok := ok & Num(c.s^, i, 2, val.second);
			IF ~ok THEN val.hour := 0; val.minute := 0; val.second := 0; t.res := MAX(t.res, incompatible) END
		ELSIF c.kind # kNull THEN t.res := MAX(t.res, incompatible)
		END
	END ReadTime;

	PROCEDURE (t: Table) ReadCurrency* (row, column: INTEGER; OUT val: Dialog.Currency);
		VAR c: Cell; i, scale: INTEGER; neg, digits, dot: BOOLEAN; v: LONGINT;
	BEGIN
		ASSERT(row >= 0, 20); ASSERT(row < t.rows, 21); ASSERT(column >= 0, 22); ASSERT(column < t.cols, 23);
		c := t.cells[row * t.cols + column]; val.val := 0; val.scale := 0;
		CASE c.kind OF
		| kInt: val.val := c.i; t.res := MAX(t.res, converted)
		| kReal:
			IF (c.r > 9.0E14) OR (c.r < -9.0E14) THEN t.res := MAX(t.res, overflow)
			ELSE
				IF c.r < 0 THEN val.val := ENTIER(c.r * 100 - 0.5) ELSE val.val := ENTIER(c.r * 100 + 0.5) END;
				val.scale := 2; t.res := MAX(t.res, converted)
			END
		| kText:	(* decimal text keeps its own scale *)
			i := 0; neg := FALSE; digits := FALSE; dot := FALSE; v := 0; scale := 0;
			IF c.s[0] = "-" THEN neg := TRUE; INC(i) END;
			WHILE ("0" <= c.s[i]) & (c.s[i] <= "9") OR (c.s[i] = ".") & ~dot DO
				IF c.s[i] = "." THEN dot := TRUE
				ELSE digits := TRUE; v := v * 10 + (ORD(c.s[i]) - ORD("0")); IF dot THEN INC(scale) END END;
				INC(i)
			END;
			IF digits & (c.s[i] = 0X) THEN
				IF neg THEN v := -v END; val.val := v; val.scale := scale
			ELSE t.res := MAX(t.res, incompatible) END
		| kBlob: t.res := MAX(t.res, incompatible)
		ELSE END
	END ReadCurrency;

	PROCEDURE Text (IN c: Cell; OUT s: SqlDrivers.String);
		VAR h: ARRAY 64 OF CHAR;
	BEGIN
		CASE c.kind OF
		| kInt: Strings.IntToString(c.i, h); NEW(s, LEN(h$) + 1); s^ := h$
		| kReal: Strings.RealToStringForm(c.r, 17, 0, 0, " ", h); NEW(s, LEN(h$) + 1); s^ := h$
		| kText: s := c.s
		| kBlob: NEW(s, 1); s[0] := 0X
		ELSE NEW(s, 1); s[0] := 0X END
	END Text;

	PROCEDURE (t: Table) ReadString* (row, column: INTEGER; OUT str: ARRAY OF CHAR);
		VAR c: Cell; s: SqlDrivers.String;
	BEGIN
		ASSERT(row >= 0, 20); ASSERT(row < t.rows, 21); ASSERT(column >= 0, 22); ASSERT(column < t.cols, 23);
		c := t.cells[row * t.cols + column];
		IF c.kind = kBlob THEN str[0] := 0X; t.res := MAX(t.res, incompatible); RETURN END;
		Text(c, s);
		IF c.kind IN {kInt, kReal} THEN t.res := MAX(t.res, converted) END;
		IF LEN(s$) >= LEN(str) THEN t.res := MAX(t.res, truncated) END;
		str := s$	(* $ copies at most LEN(str) - 1 characters on overflow *)
	END ReadString;

	PROCEDURE (t: Table) ReadVarString* (row, column: INTEGER; OUT str: SqlDrivers.String);
		VAR c: Cell;
	BEGIN
		ASSERT(row >= 0, 20); ASSERT(row < t.rows, 21); ASSERT(column >= 0, 22); ASSERT(column < t.cols, 23);
		c := t.cells[row * t.cols + column];
		IF c.kind = kBlob THEN NEW(str, 1); str[0] := 0X; t.res := MAX(t.res, incompatible); RETURN END;
		Text(c, str);
		IF c.kind IN {kInt, kReal} THEN t.res := MAX(t.res, converted) END
	END ReadVarString;

	PROCEDURE (t: Table) ReadBlob* (row, column: INTEGER; OUT len: INTEGER; OUT data: POINTER TO ARRAY OF BYTE);
		VAR c: Cell; i: INTEGER;
	BEGIN
		ASSERT(row >= 0, 20); ASSERT(row < t.rows, 21); ASSERT(column >= 0, 22); ASSERT(column < t.cols, 23);
		c := t.cells[row * t.cols + column];
		IF c.kind = kBlob THEN
			len := c.blen;
			IF (data = NIL) OR (LEN(data^) < len) THEN NEW(data, MAX(len, 1)) END;
			FOR i := 0 TO len - 1 DO data[i] := c.b[i] END
		ELSE
			len := 0; IF c.kind # kNull THEN t.res := MAX(t.res, incompatible) END
		END
	END ReadBlob;

	PROCEDURE (t: Table) ReadName* (column: INTEGER; OUT str: SqlDrivers.String);
	BEGIN
		ASSERT(column >= 0, 20); ASSERT(column < t.cols, 21);
		str := t.names[column]
	END ReadName;

	PROCEDURE (t: Table) ReadType* (column: INTEGER; OUT str: SqlDrivers.String);
	BEGIN
		ASSERT(column >= 0, 20); ASSERT(column < t.cols, 21);
		str := t.types[column]
	END ReadType;

END SqlMemTable.
