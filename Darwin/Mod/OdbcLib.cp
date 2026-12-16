MODULE DarwinOdbcLib ["iodbc"];
(* ODBC 3 driver manager (iODBC or unixODBC), ANSI entry points: text is UTF-8.
   SQLSMALLINT arguments are passed as 32-bit values; SQLRETURN is read from the
   low 16 bits by the callers (see SqlOdbc). SQLLEN/SQLULEN are 64 bits. *)
IMPORT SYSTEM;
CONST
	success* = 0; successInfo* = 1; noData* = 100;
	handleEnv* = 1; handleDbc* = 2; handleStmt* = 3;
	attrOdbcVersion* = 200; ov3* = 3; attrAutocommit* = 102; autocommitOff* = 0;
	nts* = -3; nullData* = -1;
	cChar* = 1; cBinary* = -2;
	commit* = 0; rollback* = 1;
	closeCursor* = 0;
TYPE
	Handle* = SYSTEM.ADDRESS;
PROCEDURE [ccall] AllocHandle* ["SQLAllocHandle"] (kind: INTEGER; input: Handle; VAR output: Handle): INTEGER;
PROCEDURE [ccall] FreeHandle* ["SQLFreeHandle"] (kind: INTEGER; h: Handle): INTEGER;
PROCEDURE [ccall] SetEnvAttr* ["SQLSetEnvAttr"] (env: Handle; attr: INTEGER; value: SYSTEM.ADDRESS; len: INTEGER): INTEGER;
PROCEDURE [ccall] SetConnectAttr* ["SQLSetConnectAttr"] (dbc: Handle; attr: INTEGER; value: SYSTEM.ADDRESS; len: INTEGER): INTEGER;
PROCEDURE [ccall] Connect* ["SQLConnect"] (dbc: Handle; IN dsn: ARRAY [untagged] OF SHORTCHAR; dsnLen: INTEGER;
	IN uid: ARRAY [untagged] OF SHORTCHAR; uidLen: INTEGER; IN pwd: ARRAY [untagged] OF SHORTCHAR; pwdLen: INTEGER): INTEGER;
PROCEDURE [ccall] Disconnect* ["SQLDisconnect"] (dbc: Handle): INTEGER;
PROCEDURE [ccall] ExecDirect* ["SQLExecDirect"] (stmt: Handle; IN text: ARRAY [untagged] OF SHORTCHAR; len: INTEGER): INTEGER;
PROCEDURE [ccall] NumResultCols* ["SQLNumResultCols"] (stmt: Handle; VAR n: SHORTINT): INTEGER;
PROCEDURE [ccall] DescribeCol* ["SQLDescribeCol"] (stmt: Handle; col: INTEGER; name: SYSTEM.ADDRESS; nameMax: INTEGER;
	VAR nameLen: SHORTINT; VAR sqlType: SHORTINT; VAR colSize: LONGINT; VAR decimals: SHORTINT; VAR nullable: SHORTINT): INTEGER;
PROCEDURE [ccall] Fetch* ["SQLFetch"] (stmt: Handle): INTEGER;
PROCEDURE [ccall] GetData* ["SQLGetData"] (stmt: Handle; col: INTEGER; cType: INTEGER; buf: SYSTEM.ADDRESS;
	bufLen: LONGINT; VAR ind: LONGINT): INTEGER;
PROCEDURE [ccall] BindParameter* ["SQLBindParameter"] (stmt: Handle; n: INTEGER; ioType: INTEGER; cType: INTEGER;
	sqlType: INTEGER; colSize: LONGINT; decimals: INTEGER; value: SYSTEM.ADDRESS; bufLen: LONGINT; ind: SYSTEM.ADDRESS): INTEGER;
PROCEDURE [ccall] EndTran* ["SQLEndTran"] (kind: INTEGER; h: Handle; completion: INTEGER): INTEGER;
PROCEDURE [ccall] GetDiagRec* ["SQLGetDiagRec"] (kind: INTEGER; h: Handle; rec: INTEGER; state: SYSTEM.ADDRESS;
	VAR native: INTEGER; msg: SYSTEM.ADDRESS; msgMax: INTEGER; VAR msgLen: SHORTINT): INTEGER;
END DarwinOdbcLib.
