/* Minimal ODBC 3 driver used only by run-native-sql: it answers a handful of
 * statements with fixed data so the SqlOdbc driver (BBCP, DarwinOdbcLib) can be tested
 * against a real driver manager (iODBC or unixODBC) without a database product.
 *
 *   SELECT TYPES  id INTEGER, name VARCHAR, price DECIMAL, ratio DOUBLE, img LONGVARBINARY, note LONGVARCHAR
 *                 three rows: full values; NULLs; a 20000-character note (several SQLGetData chunks)
 *   SELECT NONE   one column, no rows
 *   SELECT BLOB   one binary column: the blob bound to the last INSERT
 *   SELECT TXN    commits, rollbacks (two INTEGER columns)
 *   INSERT ...    keeps the bound parameter (SQL_C_BINARY)
 *   FAIL          SQL_ERROR with diagnostic "boom" (state HY000)
 *   anything else succeeds without a result set
 */
#include <sql.h>
#include <sqlext.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define MAXCOL 8
typedef struct { const char *name; SQLSMALLINT type; SQLULEN size; } Col;
typedef struct { int null; unsigned char *data; size_t len; } Cell;
typedef struct Stmt {
    int ncols, nrows, row; Col cols[MAXCOL]; Cell *cells; size_t offset[MAXCOL]; int done[MAXCOL];
    void *param; SQLLEN *paramInd;
} Stmt;
typedef struct { int kind; char msg[128]; } Handle;
static int commits, rollbacks;
static unsigned char *lastBlob; static size_t lastBlobLen;
static char diag[128] = "";

static Cell text(const char *s) { Cell c = {0, (unsigned char *)strdup(s), strlen(s)}; return c; }
static Cell nul(void) { Cell c = {1, NULL, 0}; return c; }

SQLRETURN SQL_API SQLAllocHandle(SQLSMALLINT t, SQLHANDLE in, SQLHANDLE *out) {
    (void)in; Handle *h = calloc(1, t == SQL_HANDLE_STMT ? sizeof(Stmt) + sizeof(Handle) : sizeof(Handle));
    if (t == SQL_HANDLE_STMT) { Stmt *s = (Stmt *)h; *out = s; return SQL_SUCCESS; }
    h->kind = t; *out = h; return SQL_SUCCESS;
}
SQLRETURN SQL_API SQLFreeHandle(SQLSMALLINT t, SQLHANDLE h) { (void)t; (void)h; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLSetEnvAttr(SQLHENV e, SQLINTEGER a, SQLPOINTER v, SQLINTEGER l) { (void)e;(void)a;(void)v;(void)l; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLSetConnectAttr(SQLHDBC c, SQLINTEGER a, SQLPOINTER v, SQLINTEGER l) { (void)c;(void)a;(void)v;(void)l; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLConnect(SQLHDBC c, SQLCHAR *dsn, SQLSMALLINT dl, SQLCHAR *u, SQLSMALLINT ul, SQLCHAR *p, SQLSMALLINT pl) {
    (void)c;(void)dl;(void)ul;(void)pl;
    snprintf(diag, sizeof diag, "%s/%s", (char *)u, (char *)p); /* checked through SELECT WHO */
    return strcmp((char *)dsn, "BBCPFixture") == 0 ? SQL_SUCCESS : SQL_ERROR;
}
SQLRETURN SQL_API SQLDisconnect(SQLHDBC c) { (void)c; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLGetInfo(SQLHDBC c, SQLUSMALLINT i, SQLPOINTER v, SQLSMALLINT l, SQLSMALLINT *n) { (void)c;(void)l; const char *r = i == SQL_DRIVER_ODBC_VER ? "03.00" : ""; if (v) strcpy((char *)v, r); if (n) *n = (SQLSMALLINT)strlen(r); return SQL_SUCCESS; }
SQLRETURN SQL_API SQLGetFunctions(SQLHDBC c, SQLUSMALLINT f, SQLUSMALLINT *e) { (void)c; if (f == SQL_API_ODBC3_ALL_FUNCTIONS) memset(e, 0xFF, SQL_API_ODBC3_ALL_FUNCTIONS_SIZE * 2); else if (e) *e = 1; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLEndTran(SQLSMALLINT t, SQLHANDLE h, SQLSMALLINT c) { (void)t;(void)h; if (c == SQL_COMMIT) commits++; else rollbacks++; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLBindParameter(SQLHSTMT hs, SQLUSMALLINT n, SQLSMALLINT io, SQLSMALLINT ct, SQLSMALLINT st, SQLULEN cs, SQLSMALLINT dd, SQLPOINTER v, SQLLEN bl, SQLLEN *ind) {
    Stmt *s = hs; (void)n;(void)io;(void)ct;(void)st;(void)cs;(void)dd;(void)bl; s->param = v; s->paramInd = ind; return SQL_SUCCESS;
}
SQLRETURN SQL_API SQLNumResultCols(SQLHSTMT hs, SQLSMALLINT *n) { *n = ((Stmt *)hs)->ncols; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLDescribeCol(SQLHSTMT hs, SQLUSMALLINT c, SQLCHAR *name, SQLSMALLINT max, SQLSMALLINT *nl, SQLSMALLINT *type, SQLULEN *size, SQLSMALLINT *dec, SQLSMALLINT *nullable) {
    Stmt *s = hs; if (c < 1 || c > s->ncols) return SQL_ERROR;
    Col *k = &s->cols[c - 1]; snprintf((char *)name, max, "%s", k->name); *nl = (SQLSMALLINT)strlen(k->name);
    *type = k->type; *size = k->size; *dec = 0; *nullable = SQL_NULLABLE; return SQL_SUCCESS;
}
SQLRETURN SQL_API SQLFetch(SQLHSTMT hs) {
    Stmt *s = hs; if (s->row + 1 >= s->nrows) return SQL_NO_DATA;
    s->row++; memset(s->offset, 0, sizeof s->offset); memset(s->done, 0, sizeof s->done); return SQL_SUCCESS;
}
SQLRETURN SQL_API SQLGetData(SQLHSTMT hs, SQLUSMALLINT c, SQLSMALLINT ct, SQLPOINTER buf, SQLLEN max, SQLLEN *ind) {
    Stmt *s = hs; if (c < 1 || c > s->ncols || s->row < 0) return SQL_ERROR;
    Cell *cell = &s->cells[s->row * s->ncols + c - 1];
    if (cell->null) { *ind = SQL_NULL_DATA; if (s->done[c - 1]) return SQL_NO_DATA; s->done[c - 1] = 1; return SQL_SUCCESS; }
    size_t remaining = cell->len - s->offset[c - 1];
    if (s->done[c - 1] && remaining == 0) return SQL_NO_DATA;
    size_t room = ct == SQL_C_CHAR ? (size_t)max - 1 : (size_t)max, n = remaining < room ? remaining : room;
    memcpy(buf, cell->data + s->offset[c - 1], n); if (ct == SQL_C_CHAR) ((char *)buf)[n] = 0;
    s->offset[c - 1] += n; s->done[c - 1] = 1; *ind = (SQLLEN)remaining;
    return remaining > n ? SQL_SUCCESS_WITH_INFO : SQL_SUCCESS;
}
static void cols(Stmt *s, int n, int rows) { s->ncols = n; s->nrows = rows; s->row = -1; s->cells = calloc((size_t)(n * (rows ? rows : 1)), sizeof(Cell)); }
SQLRETURN SQL_API SQLExecDirect(SQLHSTMT hs, SQLCHAR *sql, SQLINTEGER len) {
    Stmt *s = hs; char q[256]; (void)len; snprintf(q, sizeof q, "%s", (char *)sql); s->ncols = 0; s->nrows = 0;
    if (!strncmp(q, "FAIL", 4)) { strcpy(diag, "boom"); return SQL_ERROR; }
    if (!strcmp(q, "SELECT TYPES")) {
        static const Col k[] = {{"id", SQL_INTEGER, 10}, {"name", SQL_VARCHAR, 12}, {"price", SQL_DECIMAL, 10},
                                {"ratio", SQL_DOUBLE, 15}, {"img", SQL_LONGVARBINARY, 100}, {"note", SQL_LONGVARCHAR, 30000}};
        cols(s, 6, 3); memcpy(s->cols, k, sizeof k);
        static unsigned char bin[10] = {0, 1, 2, 3, 4, 5, 250, 251, 252, 253};
        s->cells[0] = text("1"); s->cells[1] = text("Ada \xc3\xbc\xe2\x82\xac"); s->cells[2] = text("1234.51"); s->cells[3] = text("0.25");
        s->cells[4].data = bin; s->cells[4].len = sizeof bin; s->cells[5] = text("short");
        s->cells[6] = text("-7"); for (int i = 7; i < 12; i++) s->cells[i] = nul();
        s->cells[12] = text("3"); s->cells[13] = text("long"); s->cells[14] = text("-0.5"); s->cells[15] = text("1.5e3");
        s->cells[16] = nul(); char *big = malloc(20001); memset(big, 'x', 20000); big[20000] = 0; big[0] = 'A'; big[19999] = 'Z';
        s->cells[17].data = (unsigned char *)big; s->cells[17].len = 20000;
        return SQL_SUCCESS;
    }
    if (!strcmp(q, "SELECT NONE")) { static const Col k[] = {{"n", SQL_INTEGER, 10}}; cols(s, 1, 0); s->cols[0] = k[0]; return SQL_SUCCESS; }
    if (!strcmp(q, "SELECT BLOB")) {
        static const Col k[] = {{"data", SQL_VARBINARY, 100}}; cols(s, 1, 1); s->cols[0] = k[0];
        s->cells[0].data = lastBlob; s->cells[0].len = lastBlobLen; return SQL_SUCCESS;
    }
    if (!strcmp(q, "SELECT TXN")) {
        static const Col k[] = {{"commits", SQL_INTEGER, 10}, {"rollbacks", SQL_INTEGER, 10}}; cols(s, 2, 1); memcpy(s->cols, k, sizeof k);
        char a[16], b[16]; snprintf(a, sizeof a, "%d", commits); snprintf(b, sizeof b, "%d", rollbacks);
        s->cells[0] = text(a); s->cells[1] = text(b); return SQL_SUCCESS;
    }
    if (!strcmp(q, "SELECT WHO")) {
        static const Col k[] = {{"who", SQL_VARCHAR, 40}}; cols(s, 1, 1); s->cols[0] = k[0]; s->cells[0] = text(diag); return SQL_SUCCESS;
    }
    if (!strncmp(q, "INSERT", 6)) {
        if (s->param && s->paramInd) {
            free(lastBlob); lastBlobLen = (size_t)*s->paramInd; lastBlob = malloc(lastBlobLen ? lastBlobLen : 1);
            memcpy(lastBlob, s->param, lastBlobLen);
        }
        return SQL_SUCCESS;
    }
    return SQL_SUCCESS;
}
SQLRETURN SQL_API SQLGetDiagRec(SQLSMALLINT t, SQLHANDLE h, SQLSMALLINT r, SQLCHAR *state, SQLINTEGER *native, SQLCHAR *msg, SQLSMALLINT max, SQLSMALLINT *ml) {
    (void)t;(void)h; if (r != 1) return SQL_NO_DATA;
    strcpy((char *)state, "HY000"); *native = 0; snprintf((char *)msg, max, "%s", diag); *ml = (SQLSMALLINT)strlen(diag); return SQL_SUCCESS;
}

/* ODBC 2 entry points: iODBC resolves statement allocation through these as well. */
SQLRETURN SQL_API SQLAllocEnv(SQLHENV *e) { return SQLAllocHandle(SQL_HANDLE_ENV, 0, e); }
SQLRETURN SQL_API SQLAllocConnect(SQLHENV e, SQLHDBC *c) { return SQLAllocHandle(SQL_HANDLE_DBC, e, c); }
SQLRETURN SQL_API SQLAllocStmt(SQLHDBC c, SQLHSTMT *s) { return SQLAllocHandle(SQL_HANDLE_STMT, c, s); }
SQLRETURN SQL_API SQLFreeEnv(SQLHENV e) { return SQLFreeHandle(SQL_HANDLE_ENV, e); }
SQLRETURN SQL_API SQLFreeConnect(SQLHDBC c) { return SQLFreeHandle(SQL_HANDLE_DBC, c); }
SQLRETURN SQL_API SQLFreeStmt(SQLHSTMT s, SQLUSMALLINT o) { if (o == SQL_DROP) return SQLFreeHandle(SQL_HANDLE_STMT, s); return SQL_SUCCESS; }
SQLRETURN SQL_API SQLTransact(SQLHENV e, SQLHDBC c, SQLUSMALLINT t) { return SQLEndTran(SQL_HANDLE_DBC, c, (SQLSMALLINT)t); (void)e; }
SQLRETURN SQL_API SQLError(SQLHENV e, SQLHDBC c, SQLHSTMT s, SQLCHAR *state, SQLINTEGER *n, SQLCHAR *m, SQLSMALLINT max, SQLSMALLINT *l) {
    static int once; (void)e;(void)c;(void)s; if (once++ & 1) return SQL_NO_DATA; return SQLGetDiagRec(0, 0, 1, state, n, m, max, l);
}
SQLRETURN SQL_API SQLSetStmtAttr(SQLHSTMT s, SQLINTEGER a, SQLPOINTER v, SQLINTEGER l) { (void)s;(void)a;(void)v;(void)l; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLGetConnectAttr(SQLHDBC c, SQLINTEGER a, SQLPOINTER v, SQLINTEGER l, SQLINTEGER *n) { (void)c;(void)a;(void)v;(void)l; if (n) *n = 0; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLCloseCursor(SQLHSTMT s) { (void)s; return SQL_SUCCESS; }
/* Further entry points that iODBC resolves while allocating or inspecting statements. */
SQLRETURN SQL_API SQLGetStmtAttr(SQLHSTMT s, SQLINTEGER a, SQLPOINTER v, SQLINTEGER l, SQLINTEGER *n) { (void)s;(void)a;(void)v;(void)l; if (n) *n = 0; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLSetStmtOption(SQLHSTMT s, SQLUSMALLINT o, SQLULEN v) { (void)s;(void)o;(void)v; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLSetConnectOption(SQLHDBC c, SQLUSMALLINT o, SQLULEN v) { (void)c;(void)o;(void)v; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLRowCount(SQLHSTMT s, SQLLEN *n) { (void)s; *n = 0; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLPrepare(SQLHSTMT s, SQLCHAR *q, SQLINTEGER l) { return SQLExecDirect(s, q, l); }
SQLRETURN SQL_API SQLExecute(SQLHSTMT s) { (void)s; return SQL_ERROR; }
SQLRETURN SQL_API SQLBindCol(SQLHSTMT s, SQLUSMALLINT c, SQLSMALLINT t, SQLPOINTER v, SQLLEN l, SQLLEN *i) { (void)s;(void)c;(void)t;(void)v;(void)l;(void)i; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLColAttribute(SQLHSTMT s, SQLUSMALLINT c, SQLUSMALLINT f, SQLPOINTER ch, SQLSMALLINT bl, SQLSMALLINT *sl, SQLLEN *n) { (void)s;(void)c;(void)f;(void)ch;(void)bl; if (sl) *sl = 0; if (n) *n = 0; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLGetDescField(SQLHDESC d, SQLSMALLINT r, SQLSMALLINT f, SQLPOINTER v, SQLINTEGER l, SQLINTEGER *n) { (void)d;(void)r;(void)f;(void)v;(void)l; if (n) *n = 0; return SQL_SUCCESS; }
SQLRETURN SQL_API SQLSetDescField(SQLHDESC d, SQLSMALLINT r, SQLSMALLINT f, SQLPOINTER v, SQLINTEGER l) { (void)d;(void)r;(void)f;(void)v;(void)l; return SQL_SUCCESS; }
