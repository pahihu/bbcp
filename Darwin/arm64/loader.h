#ifndef BBCP_DARWIN_LOADER_H
#define BBCP_DARWIN_LOADER_H

typedef struct BbLoader BbLoader;

/* Each process owns one module registry. Use it on the application thread. */
BbLoader *bb_loader_create(const char *directory);
void bb_loader_destroy(BbLoader *loader);
int bb_loader_call(BbLoader *loader, const char *module, const char *command, int *result);
int bb_loader_unload(BbLoader *loader, const char *module);
const char *bb_loader_error(const BbLoader *loader);

#endif
