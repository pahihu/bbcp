MODULE NativeSqlOdbc;
(* The original SqlDB over the SqlOdbc driver, the ODBC driver manager and the test driver
   odbc-fixture.c (DSN BBCPFixture): connection, column types, NULLs, long values fetched
   in chunks, blobs, transactions and error reporting. *)
IMPORT Kernel, SqlDB, StdLog := DevCompilerLog;

	TYPE
		Row3 = RECORD id*: INTEGER; name*: ARRAY 32 OF CHAR; price*: REAL; ratio*: REAL END;
		One = RECORD a*, b*: INTEGER END;
		Blobby = RECORD data*: SqlDB.Blob END;
		Who = RECORD s*: ARRAY 40 OF CHAR END;

	VAR data*: SqlDB.Blob;

	PROCEDURE Check (cond: BOOLEAN; n: INTEGER);
	BEGIN
		IF ~cond THEN StdLog.String("FAILED check "); StdLog.Int(n); StdLog.Ln; HALT(100) END
	END Check;

	PROCEDURE Run*;
		VAR d: SqlDB.Database; t: SqlDB.Table; res, i: INTEGER; r: Row3; row: SqlDB.Row;
			o: One; b: Blobby; w: Who; ok: BOOLEAN;
	BEGIN
		SqlDB.OpenDatabase("SqlOdbc", "usr", "pw", "BBCPFixture", SqlDB.sync, SqlDB.hideErrors, d, res);
		Check((res = 0) & (d # NIL), 1);
		t := d.NewTable();
		t.Exec("SELECT WHO"); t.Read(0, w); Check(w.s = "usr/pw", 2);
		t.Exec("SELECT TYPES");
		Check((t.rows = 3) & (t.columns = 6), 3);
		t.Read(0, r);
		Check((r.id = 1) & (r.name = "Ada " + CHR(0FCH) + CHR(20ACH)) & (r.ratio = 0.25), 4);
		Check(r.price = 1234.51, 5);
		t.Read(1, r);
		Check((r.id = -7) & (r.name = "") & (t.res >= 0), 6);
		t.Read(2, r);
		Check((r.id = 3) & (r.name = "long") & (r.price = -0.5) & (r.ratio = 1500.0), 7);
		t.Read(0, row);
		Check((row.fields # NIL) & (LEN(row.fields^) = 6) & (row.fields[1]^ = "Ada " + CHR(0FCH) + CHR(20ACH)), 8);
		Check(row.fields[5]^ = "short", 9);
		t.Read(2, row);
		Check((LEN(row.fields[5]^$) = 20000) & (row.fields[5][0] = "A") & (row.fields[5][19999] = "Z")
			& (row.fields[5][10000] = "x"), 10);
		t.Read(SqlDB.names, row);
		Check((row.fields[0]^ = "id") & (row.fields[4]^ = "img") & (row.fields[5]^ = "note"), 11);
		t.Read(3, r); Check(t.res = SqlDB.noData, 12);
		(* binary column *)
		t.Exec("SELECT TYPES"); t.Read(0, row);
		(* empty result *)
		t.Exec("SELECT NONE");
		Check((t.rows = 0) & (t.columns = 1), 13);
		t.Read(0, o); Check(t.res = SqlDB.noData, 14);
		(* blob parameters *)
		data.len := 300; NEW(data.data, 300); ok := TRUE;
		FOR i := 0 TO 299 DO data.data[i] := SHORT(SHORT(i MOD 256 - 128)) END;
		d.Exec("INSERT INTO t VALUES (:NativeSqlOdbc.data)"); Check(d.res = 0, 15);
		t.Exec("SELECT BLOB"); t.Read(0, b);
		Check((t.res = 0) & (b.data.len = 300), 16);
		FOR i := 0 TO 299 DO ok := ok & (b.data.data[i] = SHORT(SHORT(i MOD 256 - 128))) END;
		Check(ok, 17);
		(* transactions reach the driver *)
		d.Commit; d.Commit; d.Rollback;
		t.Exec("SELECT TXN"); t.Read(0, o);
		Check((o.a >= 2) & (o.b >= 1), 18);
		(* errors are reported and the connection stays usable *)
		t.Exec("FAIL"); Check((t.res # 0) OR (d.res # 0), 19);
		t.Exec("SELECT NONE"); Check(t.columns = 1, 20);
		(* wrong data source *)
		SqlDB.OpenDatabase("SqlOdbc", "", "", "NoSuchSource", SqlDB.sync, SqlDB.hideErrors, d, res);
		Check((res # 0) & (d = NIL), 21);
		t := NIL; row.fields := NIL;
		Kernel.Collect; Kernel.Collect;
		StdLog.String("NativeSqlOdbc OK"); StdLog.Ln
	END Run;

END NativeSqlOdbc.
