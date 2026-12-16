MODULE SqlSqlite;
(**
	SqlDrivers implementation on SQLite 3 (the system libsqlite3 through DarwinSqliteLib).
	Protocol "SqlSqlite"; datasource = database file name (":memory:" and "" are allowed);
	id and password are ignored. Execution is synchronous. A transaction is open at all
	times: Commit(TRUE) commits, Commit(FALSE) rolls back, and a new one starts.
	A result table is read completely when the statement is executed.
**)

	IMPORT SYSTEM, Dialog, SqlDrivers, M := SqlMemTable, Lib := DarwinSqliteLib;

	CONST
		maxCol = 1024;

	TYPE
		SqlDriver = POINTER TO RECORD (SqlDrivers.Driver)
			db: Lib.Handle;
			started: BOOLEAN;	(* BeginExec succeeded, EndExec pending *)
			stmt: Lib.Handle;
			show: BOOLEAN
		END;

	PROCEDURE Message (d: SqlDriver; IN what: ARRAY OF CHAR);
		VAR s: SqlDrivers.String;
	BEGIN
		IF d.show THEN
			M.FromC(Lib.errmsg(d.db), -1, s);
			Dialog.ShowParamMsg("^0: ^1", what, s^, "")
		END
	END Message;

	(* low-level execution of statements without result *)

	PROCEDURE Run (d: SqlDriver; IN sql: ARRAY OF SHORTCHAR): INTEGER;
		VAR st: Lib.Handle; rc, r2: INTEGER;
	BEGIN
		st := 0;
		rc := Lib.prepare(d.db, sql, -1, st, 0);
		IF rc = Lib.OK THEN
			REPEAT rc := Lib.step(st) UNTIL rc # Lib.ROW;
			r2 := Lib.finalize(st);
			IF rc = Lib.DONE THEN rc := Lib.OK END
		END;
		RETURN rc
	END Run;

	(* driver *)

	PROCEDURE (d: SqlDriver) Ready (): BOOLEAN;
	BEGIN
		RETURN TRUE
	END Ready;

	PROCEDURE (d: SqlDriver) EndOpen (OUT res: INTEGER);
	BEGIN
		res := 0
	END EndOpen;

	PROCEDURE (d: SqlDriver) Cleanup-;
		VAR rc: INTEGER;
	BEGIN
		IF d.stmt # 0 THEN rc := Lib.finalize(d.stmt); d.stmt := 0 END;
		IF d.db # 0 THEN rc := Lib.close(d.db); d.db := 0 END
	END Cleanup;

	PROCEDURE (d: SqlDriver) BeginExec (IN statement: ARRAY OF CHAR; data: SqlDrivers.Blob;
														async, showErrors: BOOLEAN; OUT res: INTEGER);
		VAR b: POINTER TO ARRAY OF SHORTCHAR; rc, n: INTEGER; blob: SqlDrivers.Blob;
	BEGIN
		ASSERT(statement # "", 20); ASSERT(~d.started, 21);
		d.show := showErrors; res := 1;
		IF d.stmt # 0 THEN rc := Lib.finalize(d.stmt); d.stmt := 0 END;
		M.ToUtf8(statement, b);
		rc := Lib.prepare(d.db, b^, -1, d.stmt, 0);
		IF rc # Lib.OK THEN Message(d, "SqlSqlite prepare"); d.stmt := 0; RETURN END;
		IF d.stmt = 0 THEN RETURN END;	(* comment or empty statement *)
		n := 1; blob := data;
		WHILE (blob # NIL) & (rc = Lib.OK) DO
			IF blob.len > 0 THEN rc := Lib.bindBlob(d.stmt, n, SYSTEM.ADR(blob.data[0]), blob.len, Lib.TRANSIENT)
			ELSE rc := Lib.bindBlob(d.stmt, n, 0, 0, Lib.TRANSIENT) END;
			INC(n); blob := blob.next
		END;
		IF rc # Lib.OK THEN Message(d, "SqlSqlite bind"); rc := Lib.finalize(d.stmt); d.stmt := 0; RETURN END;
		d.started := TRUE; res := 0
	END BeginExec;

	PROCEDURE (d: SqlDriver) EndExec (VAR t: SqlDrivers.Table; OUT rows, columns, res: INTEGER);
		VAR tab: M.Table; rc, cols, c, row, ty, rcf, n, i: INTEGER; p: SYSTEM.ADDRESS; x: BYTE;
			s, nm, tp: SqlDrivers.String; text: SqlDrivers.String; data: POINTER TO ARRAY OF BYTE;
	BEGIN
		ASSERT(d.started, 20);
		d.started := FALSE; t := NIL; rows := 0; columns := 0; res := 1;
		IF d.stmt = 0 THEN res := 0; RETURN END;
		cols := Lib.columnCount(d.stmt);
		IF cols = 0 THEN
			REPEAT rc := Lib.step(d.stmt) UNTIL rc # Lib.ROW;
			rcf := Lib.finalize(d.stmt); d.stmt := 0;
			IF rc = Lib.DONE THEN res := 0 ELSE Message(d, "SqlSqlite execute") END;
			RETURN
		END;
		IF cols > maxCol THEN rcf := Lib.finalize(d.stmt); d.stmt := 0; RETURN END;
		tab := M.New(d, cols);
		LOOP
			rc := Lib.step(d.stmt);
			IF rc # Lib.ROW THEN EXIT END;
			row := tab.AddRow();
			FOR c := 0 TO cols - 1 DO
				ty := Lib.columnType(d.stmt, c);
				CASE ty OF
				| Lib.tInteger: tab.SetInt(row, c, Lib.columnInt64(d.stmt, c))
				| Lib.tFloat: tab.SetReal(row, c, Lib.columnDouble(d.stmt, c))
				| Lib.tText:
					p := Lib.columnText(d.stmt, c); M.FromC(p, Lib.columnBytes(d.stmt, c), text);
					tab.SetText(row, c, text)
				| Lib.tBlob:
					p := Lib.columnBlob(d.stmt, c); n := Lib.columnBytes(d.stmt, c);
					NEW(data, MAX(n, 1));
					FOR i := 0 TO n - 1 DO SYSTEM.GET(p + i, x); data[i] := x END;
					tab.SetBlob(row, c, n, data)
				ELSE (* NULL *)
				END
			END
		END;
		IF rc # Lib.DONE THEN
			Message(d, "SqlSqlite fetch"); rcf := Lib.finalize(d.stmt); d.stmt := 0;
			tab.Close; RETURN
		END;
		FOR c := 0 TO cols - 1 DO
			M.FromC(Lib.columnName(d.stmt, c), -1, nm);
			p := Lib.columnDecltype(d.stmt, c);
			IF p # 0 THEN M.FromC(p, -1, tp)
			ELSE
				NEW(tp, 8); tp^ := "NULL";
				IF tab.rows > 0 THEN
					CASE tab.Kind(0, c) OF
					| M.kInt: tp^ := "INTEGER"
					| M.kReal: tp^ := "FLOAT"
					| M.kText: tp^ := "TEXT"
					| M.kBlob: tp^ := "BLOB"
					ELSE END
				END
			END;
			tab.SetColumnUtf8(c, nm, tp)
		END;
		rcf := Lib.finalize(d.stmt); d.stmt := 0;
		t := tab; rows := tab.rows; columns := cols; res := 0
	END EndExec;

	PROCEDURE (d: SqlDriver) Commit (accept: BOOLEAN; OUT res: INTEGER);
		VAR rc: INTEGER;
	BEGIN
		IF accept THEN rc := Run(d, "COMMIT") ELSE rc := Run(d, "ROLLBACK") END;
		IF rc = Lib.OK THEN rc := Run(d, "BEGIN") END;
		IF rc = Lib.OK THEN res := 0 ELSE res := 1; Message(d, "SqlSqlite commit") END
	END Commit;

	PROCEDURE Open* (id, password, datasource: ARRAY OF CHAR; async, showErr: BOOLEAN;
										OUT d: SqlDrivers.Driver; OUT res: INTEGER);
		VAR drv: SqlDriver; b: POINTER TO ARRAY OF SHORTCHAR; rc: INTEGER; name: ARRAY 8 OF SHORTCHAR;
	BEGIN
		d := NIL; res := 1;
		IF datasource = "" THEN datasource := ":memory:" END;
		M.ToUtf8(datasource, b);
		NEW(drv); drv.Init("?");
		rc := Lib.open(b^, drv.db);
		IF rc = Lib.OK THEN
			rc := Run(drv, "BEGIN");
			IF rc = Lib.OK THEN d := drv; res := 0
			ELSE
				IF showErr THEN drv.show := TRUE; Message(drv, "SqlSqlite open") END;
				drv.Close
			END
		ELSE
			IF showErr THEN drv.show := TRUE; Message(drv, "SqlSqlite open") END;
			drv.Close
		END
	END Open;

END SqlSqlite.
