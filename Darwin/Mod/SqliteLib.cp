MODULE DarwinSqliteLib ["sqlite3"];
(* SQLite 3 C API, fixed prototypes only. Pointers are plain addresses. *)
IMPORT SYSTEM;
CONST
	OK* = 0; ROW* = 100; DONE* = 101;
	tInteger* = 1; tFloat* = 2; tText* = 3; tBlob* = 4; tNull* = 5;
	TRANSIENT* = -1;	(* SQLITE_TRANSIENT destructor: copy the data *)
TYPE
	Handle* = SYSTEM.ADDRESS;
PROCEDURE [ccall] open* ["sqlite3_open"] (IN filename: ARRAY [untagged] OF SHORTCHAR; VAR db: Handle): INTEGER;
PROCEDURE [ccall] close* ["sqlite3_close_v2"] (db: Handle): INTEGER;
PROCEDURE [ccall] prepare* ["sqlite3_prepare_v2"] (db: Handle; IN sql: ARRAY [untagged] OF SHORTCHAR;
	nbyte: INTEGER; VAR stmt: Handle; tail: SYSTEM.ADDRESS): INTEGER;
PROCEDURE [ccall] step* ["sqlite3_step"] (stmt: Handle): INTEGER;
PROCEDURE [ccall] finalize* ["sqlite3_finalize"] (stmt: Handle): INTEGER;
PROCEDURE [ccall] errmsg* ["sqlite3_errmsg"] (db: Handle): SYSTEM.ADDRESS;
PROCEDURE [ccall] columnCount* ["sqlite3_column_count"] (stmt: Handle): INTEGER;
PROCEDURE [ccall] columnName* ["sqlite3_column_name"] (stmt: Handle; i: INTEGER): SYSTEM.ADDRESS;
PROCEDURE [ccall] columnDecltype* ["sqlite3_column_decltype"] (stmt: Handle; i: INTEGER): SYSTEM.ADDRESS;
PROCEDURE [ccall] columnType* ["sqlite3_column_type"] (stmt: Handle; i: INTEGER): INTEGER;
PROCEDURE [ccall] columnInt64* ["sqlite3_column_int64"] (stmt: Handle; i: INTEGER): LONGINT;
PROCEDURE [ccall] columnDouble* ["sqlite3_column_double"] (stmt: Handle; i: INTEGER): REAL;
PROCEDURE [ccall] columnText* ["sqlite3_column_text"] (stmt: Handle; i: INTEGER): SYSTEM.ADDRESS;
PROCEDURE [ccall] columnBlob* ["sqlite3_column_blob"] (stmt: Handle; i: INTEGER): SYSTEM.ADDRESS;
PROCEDURE [ccall] columnBytes* ["sqlite3_column_bytes"] (stmt: Handle; i: INTEGER): INTEGER;
PROCEDURE [ccall] bindBlob* ["sqlite3_bind_blob"] (stmt: Handle; i: INTEGER; data: SYSTEM.ADDRESS;
	n: INTEGER; destructor: SYSTEM.ADDRESS): INTEGER;
END DarwinSqliteLib.
