#ifndef BBCP_DARWIN_MODULE_H
#define BBCP_DARWIN_MODULE_H

/* Native C backend ABI for images loaded by dyld (or dlopen on Linux).
 * The arm64 symbol files are consumed by the compiler only. */
#define BBCP_MODULE_ABI 2u
#define BBCP_MODULE_SYMBOL "bbcp_module_v2"
/* Optional query for modules with heap record tags resident in their image. */
#define BBCP_RECORDS_SYMBOL "bbcp_module_records_live_v2"

typedef void (*BbProc)(void);

enum BbCommandKind { BB_PROCEDURE, BB_VOID_COMMAND, BB_INTEGER_COMMAND };

typedef struct {
    const char *name;
    int fingerprint;
    enum BbCommandKind command;
    BbProc code;
} BbExport;

typedef struct {
    const char *module;
    const char *name;
    int fingerprint;
} BbImport;

typedef struct {
    unsigned abi;
    const char *name;
    const char *const *dependencies;
    unsigned dependency_count;
    const BbImport *imports;
    BbProc *slots;
    unsigned import_count;
    const BbExport *exports;
    unsigned export_count;
    void (*initialize)(void);
    void (*finalize)(void);
} BbModule;

#endif
