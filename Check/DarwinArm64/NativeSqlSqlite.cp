MODULE NativeSqlSqlite;
(* The original SqlDB (embedded variables, Row, blobs, dates, currency, commit/rollback,
   read past the end) over the SqlSqlite driver and the system SQLite library. *)
IMPORT Kernel, Dates, Dialog, SqlDB, StdLog := DevCompilerLog;

	TYPE
		Person* = RECORD
			id*: INTEGER;
			name*: ARRAY 32 OF CHAR;
			score*: REAL;
			born*: Dates.Date;
			at*: Dates.Time;
			price*: Dialog.Currency;
			img*: SqlDB.Blob
		END;

		One = RECORD v*: INTEGER END;
		Pair = RECORD id*: INTEGER; name*: ARRAY 32 OF CHAR END;

	VAR
		p*: Person;
		limit*: INTEGER;
		pattern*: ARRAY 16 OF CHAR;

	PROCEDURE Check (cond: BOOLEAN; n: INTEGER);
	BEGIN
		IF ~cond THEN StdLog.String("FAILED check "); StdLog.Int(n); StdLog.Ln; HALT(100) END
	END Check;

	PROCEDURE Insert (d: SqlDB.Database; id: INTEGER; IN name: ARRAY OF CHAR; score: REAL; blobLen: INTEGER);
		VAR i: INTEGER;
	BEGIN
		p.id := id; p.name := name$; p.score := score;
		p.born.year := 1990 + id; p.born.month := 2; p.born.day := 28;
		p.at.hour := 7; p.at.minute := 5; p.at.second := 9;
		p.price.val := 123450 + id; p.price.scale := 2;
		p.img.len := blobLen; NEW(p.img.data, MAX(blobLen, 1));
		FOR i := 0 TO blobLen - 1 DO p.img.data[i] := SHORT(SHORT((i + id) MOD 256 - 128)) END;
		d.Exec("INSERT INTO t VALUES (:NativeSqlSqlite.p)");
		Check(d.res = 0, 10 + id)
	END Insert;

	PROCEDURE Run*;
		VAR d: SqlDB.Database; t, t2: SqlDB.Table; res, i: INTEGER; q: Person; row: SqlDB.Row;
			n: INTEGER; ok: BOOLEAN; o: One; pr: Pair;
	BEGIN
		SqlDB.OpenDatabase("SqlSqlite", "", "", ":memory:", SqlDB.sync, SqlDB.hideErrors, d, res);
		Check((res = 0) & (d # NIL), 1);
		d.Exec("CREATE TABLE t (id INTEGER, name TEXT, score REAL, born TEXT, at TEXT, price TEXT, img BLOB)");
		Check(d.res = 0, 2);
		Insert(d, 1, "Ada Lovelace", 3.25, 0);
		Insert(d, 2, "Gr" + CHR(0FCH) + CHR(0DFH) + "e " + CHR(20ACH), -0.5, 300);
		Insert(d, 3, "it's quoted", 1.0E10, 5);
		d.Commit;
		t := d.NewTable();
		t.Exec("SELECT * FROM t ORDER BY id");
		Check((t.rows = 3) & (t.columns = 7), 3);
		t.Read(0, q);
		Check(t.res = 0, 4);
		Check((q.id = 1) & (q.name = "Ada Lovelace") & (q.score = 3.25), 5);
		Check((q.born.year = 1991) & (q.born.month = 2) & (q.born.day = 28), 6);
		Check((q.at.hour = 7) & (q.at.minute = 5) & (q.at.second = 9), 7);
		Check((q.price.val = 123451) & (q.price.scale = 2) & (q.img.len = 0), 8);
		t.Read(1, q);
		Check((q.name = "Gr" + CHR(0FCH) + CHR(0DFH) + "e " + CHR(20ACH)) & (q.score = -0.5), 9);
		Check(q.img.len = 300, 30); ok := TRUE;
		FOR i := 0 TO 299 DO ok := ok & (q.img.data[i] = SHORT(SHORT((i + 2) MOD 256 - 128))) END;
		Check(ok, 31);
		t.Read(2, q); Check((q.name = "it's quoted") & (q.score = 1.0E10) & (q.img.len = 5), 32);
		(* generic rows *)
		t.Read(0, row);
		Check((row.fields # NIL) & (LEN(row.fields^) = 7), 33);
		Check((row.fields[0]^ = "1") & (row.fields[1]^ = "Ada Lovelace") & (row.fields[3]^ = "1991/02/28"), 34);
		(* names and types *)
		t.Read(SqlDB.names, row); Check((row.fields[0]^ = "id") & (row.fields[6]^ = "img"), 35);
		t.Read(-2, row); Check((row.fields[1]^ = "TEXT") & (row.fields[2]^ = "REAL"), 36);
		(* past the end clears and reports noData *)
		t.Read(3, q); Check((t.res = SqlDB.noData) & (q.id = 0) & (q.name = ""), 37);
		(* conversions and selection with embedded variables *)
		limit := 2; pattern := "Ada%";
		t2 := d.NewTable();
		t2.Exec("SELECT id, name FROM t WHERE id >= :NativeSqlSqlite.limit OR name LIKE :NativeSqlSqlite.pattern ORDER BY id");
		Check((t2.rows = 3) & (t2.columns = 2), 38);
		t2.Read(1, pr); Check((pr.id = 2) & (pr.name # "") & (t2.res = 0), 39);
		t2.Exec("SELECT name FROM t WHERE id = 1");
		t2.Read(0, o); Check(t2.res = SqlDB.incompatible, 40);
		t2.Exec("SELECT score FROM t WHERE id = 3");
		t2.Read(0, o); Check(o.v = 0, 41);	(* 1e10 does not fit an INTEGER *)
		Check(t2.res = SqlDB.overflow, 42);
		(* rollback discards, commit keeps *)
		Insert(d, 4, "temporary", 0.0, 0);
		d.Rollback;
		t2.Exec("SELECT COUNT(*) FROM t"); t2.Read(0, o); Check(o.v = 3, 43);
		Insert(d, 5, "kept", 0.0, 0); d.Commit;
		t2.Exec("SELECT COUNT(*) FROM t"); t2.Read(0, o); Check(o.v = 4, 44);
		(* errors are reported, not trapped, and the database stays usable *)
		t2.Exec("SELECT * FROM missing_table");
		Check((t2.res # 0) OR (d.res # 0), 45);
		t2.Exec("SELECT COUNT(*) FROM t"); t2.Read(0, o); Check((o.v = 4) & (t2.res = 0), 46);
		(* a statement without result *)
		d.Exec("DELETE FROM t WHERE id = 5"); Check(d.res = 0, 47);
		t2.Exec("SELECT COUNT(*) FROM t"); t2.Read(0, o); Check(o.v = 3, 48);
		(* unknown protocols and databases *)
		SqlDB.OpenDatabase("NoSuchDriver", "", "", "x", SqlDB.sync, SqlDB.hideErrors, d, res);
		Check((res # 0) & (d = NIL), 49);
		SqlDB.OpenDatabase("SqlSqlite", "", "", "/nonexistent-directory/x.db", SqlDB.sync, SqlDB.hideErrors, d, res);
		Check((res # 0) & (d = NIL), 50);
		t := NIL; t2 := NIL; row.fields := NIL;
		Kernel.Collect; Kernel.Collect;
		StdLog.String("NativeSqlSqlite OK"); StdLog.Ln
	END Run;

END NativeSqlSqlite.
