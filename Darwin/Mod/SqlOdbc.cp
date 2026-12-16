MODULE SqlOdbc;
(**
	SqlDrivers implementation on an ODBC 3 driver manager (iODBC, or unixODBC when iODBC is not
	installed; see DarwinOdbcLib). Protocol "SqlOdbc" as in the original documentation;
	datasource = a data source name configured for the driver manager (odbc.ini), id and
	password are passed to SQLConnect. Execution is synchronous; autocommit is off, Commit(accept)
	ends the transaction. Parameters of type SqlDB.Blob are bound as SQL_C_BINARY ("?" placeholders).
	Result sets are fetched completely when the statement is executed (SqlMemTable): integer,
	float and binary columns keep their value, everything else is delivered as text.
**)

	IMPORT SYSTEM, Dialog, SqlDrivers, M := SqlMemTable, Strings, Lib := DarwinOdbcLib;

	CONST
		maxCol = 1024;
		chunk = 8192;

	TYPE
		Param = POINTER TO RECORD
			ind: LONGINT;	(* the driver reads the length through this address *)
			data: POINTER TO ARRAY OF BYTE;
			next: Param
		END;

		OdbcDriver = POINTER TO RECORD (SqlDrivers.Driver)
			env, dbc, stmt: Lib.Handle;
			connected, started: BOOLEAN;
			params: Param;
			show: BOOLEAN
		END;

	PROCEDURE RC (r: INTEGER): INTEGER;
		(* SQLRETURN is a 16 bit value *)
	BEGIN
		r := r MOD 65536;
		IF r >= 32768 THEN r := r - 65536 END;
		RETURN r
	END RC;

	PROCEDURE Ok (r: INTEGER): BOOLEAN;
	BEGIN
		r := RC(r);
		RETURN (r = Lib.success) OR (r = Lib.successInfo)
	END Ok;

	PROCEDURE Diag (kind: INTEGER; h: Lib.Handle; OUT s: SqlDrivers.String);
		VAR state: ARRAY 8 OF BYTE; msg: POINTER TO ARRAY OF BYTE; native, r: INTEGER; len: SHORTINT;
	BEGIN
		NEW(msg, 1024); len := 0; native := 0;
		r := RC(Lib.GetDiagRec(kind, h, 1, SYSTEM.ADR(state), native, SYSTEM.ADR(msg[0]), 1000, len));
		IF (r = Lib.success) OR (r = Lib.successInfo) THEN M.FromC(SYSTEM.ADR(msg[0]), -1, s)
		ELSE NEW(s, 24); s^ := "no diagnostic available" END
	END Diag;

	PROCEDURE Message (d: OdbcDriver; kind: INTEGER; h: Lib.Handle; IN what: ARRAY OF CHAR);
		VAR s: SqlDrivers.String;
	BEGIN
		IF d.show THEN Diag(kind, h, s); Dialog.ShowParamMsg("^0: ^1", what, s^, "") END
	END Message;

	PROCEDURE Release (d: OdbcDriver);
		VAR r: INTEGER;
	BEGIN
		IF d.stmt # 0 THEN r := Lib.FreeHandle(Lib.handleStmt, d.stmt); d.stmt := 0 END;
		IF d.connected THEN r := Lib.Disconnect(d.dbc); d.connected := FALSE END;
		IF d.dbc # 0 THEN r := Lib.FreeHandle(Lib.handleDbc, d.dbc); d.dbc := 0 END;
		IF d.env # 0 THEN r := Lib.FreeHandle(Lib.handleEnv, d.env); d.env := 0 END
	END Release;

	PROCEDURE TypeName (t: INTEGER; OUT s: ARRAY OF CHAR);
	BEGIN
		CASE t OF
		| 1: s := "CHAR" | 12: s := "VARCHAR" | -1: s := "LONGVARCHAR"
		| -8: s := "WCHAR" | -9: s := "WVARCHAR" | -10: s := "WLONGVARCHAR"
		| 2: s := "NUMERIC" | 3: s := "DECIMAL" | 4: s := "INTEGER" | 5: s := "SMALLINT"
		| 6: s := "FLOAT" | 7: s := "REAL" | 8: s := "DOUBLE" | -5: s := "BIGINT" | -6: s := "TINYINT" | -7: s := "BIT"
		| 9, 91: s := "DATE" | 10, 92: s := "TIME" | 11, 93: s := "TIMESTAMP"
		| -2: s := "BINARY" | -3: s := "VARBINARY" | -4: s := "LONGVARBINARY"
		ELSE s := "UNKNOWN" END
	END TypeName;

	(* fetch one column value into the table; binary selects SQL_C_BINARY *)
	PROCEDURE GetColumn (d: OdbcDriver; col: INTEGER; binary: BOOLEAN;
											OUT n: INTEGER; OUT isNull: BOOLEAN; OUT data: POINTER TO ARRAY OF BYTE);
		VAR buf, all, bigger: POINTER TO ARRAY OF BYTE; ind: LONGINT; r, got, i, ctype, cap: INTEGER; room: LONGINT;
	BEGIN
		NEW(buf, chunk); NEW(all, chunk); cap := chunk; n := 0; isNull := FALSE;
		IF binary THEN ctype := Lib.cBinary ELSE ctype := Lib.cChar END;
		LOOP
			ind := 0;
			r := RC(Lib.GetData(d.stmt, col, ctype, SYSTEM.ADR(buf[0]), chunk, ind));
			IF (r # Lib.success) & (r # Lib.successInfo) THEN EXIT END;	(* also SQL_NO_DATA after the last chunk *)
			IF ind = Lib.nullData THEN isNull := TRUE; EXIT END;
			room := chunk; IF ~binary THEN room := chunk - 1 END;
			IF (ind >= 0) & (ind < room) THEN got := SHORT(ind) ELSE got := SHORT(room) END;
			IF n + got > cap THEN
				NEW(bigger, 2 * (n + got)); cap := 2 * (n + got);
				FOR i := 0 TO n - 1 DO bigger[i] := all[i] END;
				all := bigger
			END;
			FOR i := 0 TO got - 1 DO all[n + i] := buf[i] END;
			INC(n, got);
			IF r = Lib.success THEN EXIT END
		END;
		data := all
	END GetColumn;

	PROCEDURE FillTable (d: OdbcDriver; cols: INTEGER; OUT t: M.Table; OUT ok: BOOLEAN);
		VAR types: POINTER TO ARRAY OF INTEGER; c, r, row, n, i: INTEGER; tab: M.Table;
			name: POINTER TO ARRAY OF BYTE; nameLen, sqlType, dec, nullable: SHORTINT; size: LONGINT;
			nm, tp: SqlDrivers.String; tn: ARRAY 24 OF CHAR; text: SqlDrivers.String; data: POINTER TO ARRAY OF BYTE;
			isNull: BOOLEAN; x: LONGINT; y: REAL; res, k: INTEGER;
	BEGIN
		ok := FALSE; t := NIL;
		tab := M.New(d, cols); NEW(types, cols); NEW(name, 512);
		FOR c := 0 TO cols - 1 DO
			nameLen := 0; sqlType := 0; size := 0; dec := 0; nullable := 0;
			name[0] := 0;
			r := RC(Lib.DescribeCol(d.stmt, c + 1, SYSTEM.ADR(name[0]), 500, nameLen, sqlType, size, dec, nullable));
			IF (r # Lib.success) & (r # Lib.successInfo) THEN Message(d, Lib.handleStmt, d.stmt, "SqlOdbc describe"); RETURN END;
			types[c] := sqlType;
			M.FromC(SYSTEM.ADR(name[0]), -1, nm);
			TypeName(sqlType, tn); NEW(tp, LEN(tn$) + 1); tp^ := tn$;
			tab.SetColumnUtf8(c, nm, tp)
		END;
		LOOP
			r := RC(Lib.Fetch(d.stmt));
			IF r = Lib.noData THEN EXIT END;
			IF (r # Lib.success) & (r # Lib.successInfo) THEN Message(d, Lib.handleStmt, d.stmt, "SqlOdbc fetch"); RETURN END;
			row := tab.AddRow();
			FOR c := 0 TO cols - 1 DO
				CASE types[c] OF
				| -2, -3, -4:
					GetColumn(d, c + 1, TRUE, n, isNull, data);
					IF ~isNull THEN tab.SetBlob(row, c, n, data) END
				ELSE
					GetColumn(d, c + 1, FALSE, n, isNull, data);
					IF ~isNull THEN
						data[n] := 0;
						M.FromC(SYSTEM.ADR(data[0]), n, text);
						CASE types[c] OF
						| 4, 5, -5, -6, -7:
							Strings.StringToLInt(text^, x, res);
							IF res = 0 THEN tab.SetInt(row, c, x) ELSE tab.SetText(row, c, text) END
						| 6, 7, 8:
							k := 0; WHILE text[k] # 0X DO IF text[k] = "e" THEN text[k] := "E" END; INC(k) END;	(* CP exponent letter *)
							Strings.StringToReal(text^, y, res);
							IF res = 0 THEN tab.SetReal(row, c, y) ELSE tab.SetText(row, c, text) END
						ELSE tab.SetText(row, c, text)
						END
					END
				END
			END
		END;
		t := tab; ok := TRUE
	END FillTable;

	(* driver *)

	PROCEDURE (d: OdbcDriver) Ready (): BOOLEAN;
	BEGIN
		RETURN TRUE
	END Ready;

	PROCEDURE (d: OdbcDriver) EndOpen (OUT res: INTEGER);
	BEGIN
		res := 0
	END EndOpen;

	PROCEDURE (d: OdbcDriver) Cleanup-;
	BEGIN
		Release(d)
	END Cleanup;

	PROCEDURE (d: OdbcDriver) BeginExec (IN statement: ARRAY OF CHAR; data: SqlDrivers.Blob;
														async, showErrors: BOOLEAN; OUT res: INTEGER);
		VAR b: POINTER TO ARRAY OF SHORTCHAR; r, n: INTEGER; blob: SqlDrivers.Blob; p, last: Param;
	BEGIN
		ASSERT(statement # "", 20); ASSERT(~d.started, 21);
		d.show := showErrors; res := 1; d.params := NIL; last := NIL;
		IF d.stmt # 0 THEN r := Lib.FreeHandle(Lib.handleStmt, d.stmt); d.stmt := 0 END;
		IF ~Ok(Lib.AllocHandle(Lib.handleStmt, d.dbc, d.stmt)) THEN d.stmt := 0; RETURN END;
		n := 1; blob := data;
		WHILE blob # NIL DO
			NEW(p); p.data := blob.data; p.ind := blob.len;
			IF last = NIL THEN d.params := p ELSE last.next := p END; last := p;
			IF blob.len > 0 THEN
				r := Lib.BindParameter(d.stmt, n, 1, Lib.cBinary, -4, blob.len, 0, SYSTEM.ADR(blob.data[0]), blob.len, SYSTEM.ADR(p.ind))
			ELSE
				r := Lib.BindParameter(d.stmt, n, 1, Lib.cBinary, -4, 1, 0, 0, 0, SYSTEM.ADR(p.ind))
			END;
			IF ~Ok(r) THEN Message(d, Lib.handleStmt, d.stmt, "SqlOdbc bind"); RETURN END;
			INC(n); blob := blob.next
		END;
		M.ToUtf8(statement, b);
		r := Lib.ExecDirect(d.stmt, b^, Lib.nts);
		IF ~Ok(r) & (RC(r) # Lib.noData) THEN Message(d, Lib.handleStmt, d.stmt, "SqlOdbc execute"); RETURN END;
		d.started := TRUE; res := 0
	END BeginExec;

	PROCEDURE (d: OdbcDriver) EndExec (VAR t: SqlDrivers.Table; OUT rows, columns, res: INTEGER);
		VAR cols: SHORTINT; tab: M.Table; ok: BOOLEAN; r: INTEGER;
	BEGIN
		ASSERT(d.started, 20);
		d.started := FALSE; t := NIL; rows := 0; columns := 0; res := 1; cols := 0;
		IF ~Ok(Lib.NumResultCols(d.stmt, cols)) THEN Message(d, Lib.handleStmt, d.stmt, "SqlOdbc columns")
		ELSIF cols = 0 THEN res := 0
		ELSIF cols > maxCol THEN (* unsupported *)
		ELSE
			FillTable(d, cols, tab, ok);
			IF ok THEN t := tab; rows := tab.rows; columns := cols; res := 0
			ELSIF tab # NIL THEN tab.Close END
		END;
		r := Lib.FreeHandle(Lib.handleStmt, d.stmt); d.stmt := 0; d.params := NIL
	END EndExec;

	PROCEDURE (d: OdbcDriver) Commit (accept: BOOLEAN; OUT res: INTEGER);
		VAR completion: INTEGER;
	BEGIN
		IF accept THEN completion := Lib.commit ELSE completion := Lib.rollback END;
		IF Ok(Lib.EndTran(Lib.handleDbc, d.dbc, completion)) THEN res := 0
		ELSE res := 1; Message(d, Lib.handleDbc, d.dbc, "SqlOdbc commit") END
	END Commit;

	PROCEDURE Open* (id, password, datasource: ARRAY OF CHAR; async, showErr: BOOLEAN;
										OUT d: SqlDrivers.Driver; OUT res: INTEGER);
		VAR drv: OdbcDriver; ds, uid, pwd: POINTER TO ARRAY OF SHORTCHAR; ok: BOOLEAN;
	BEGIN
		d := NIL; res := 1;
		NEW(drv); drv.Init("?"); drv.show := showErr;
		ok := Ok(Lib.AllocHandle(Lib.handleEnv, 0, drv.env));
		IF ok THEN
			ok := Ok(Lib.SetEnvAttr(drv.env, Lib.attrOdbcVersion, Lib.ov3, 0))
				& Ok(Lib.AllocHandle(Lib.handleDbc, drv.env, drv.dbc))
		END;
		IF ok THEN
			M.ToUtf8(datasource, ds); M.ToUtf8(id, uid); M.ToUtf8(password, pwd);
			ok := Ok(Lib.SetConnectAttr(drv.dbc, Lib.attrAutocommit, Lib.autocommitOff, -5));
			IF ok THEN
				IF Ok(Lib.Connect(drv.dbc, ds^, Lib.nts, uid^, Lib.nts, pwd^, Lib.nts)) THEN drv.connected := TRUE
				ELSE Message(drv, Lib.handleDbc, drv.dbc, "SqlOdbc connect"); ok := FALSE END
			END
		END;
		IF ok THEN d := drv; res := 0 ELSE drv.Close END
	END Open;

END SqlOdbc.
