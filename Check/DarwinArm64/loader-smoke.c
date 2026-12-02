#include "loader.h"

#include <stdio.h>
#include <string.h>

static int command(BbLoader *loader, const char *name, int expected)
{
    int result;
    if (!bb_loader_call(loader, "NativeWorker", name, &result)) {
        fprintf(stderr, "%s\n", bb_loader_error(loader));
        return 0;
    }
    if (result != expected) {
        fprintf(stderr, "NativeWorker.%s returned %d, expected %d\n", name, result, expected);
        return 0;
    }
    return 1;
}

static int rejects(BbLoader *loader, const char *name, const char *message)
{
    int result;
    if (bb_loader_call(loader, "NativeWorker", name, &result) ||
        !strstr(bb_loader_error(loader), message)) {
        fprintf(stderr, "Unexpected result for %s: %s\n", name, bb_loader_error(loader));
        return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        return 1;
    }
    BbLoader *loader = bb_loader_create(argv[1]);
    if (!loader) {
        perror(argv[1]);
        return 1;
    }
    int ok = rejects(loader, "Missing", "not an exported command") &&
        command(loader, "Main", 41) &&
        command(loader, "Tick", 0) &&
        command(loader, "Main", 42) &&
        rejects(loader, "Missing", "not an exported command") &&
        command(loader, "Main", 42);
    if (ok && (bb_loader_unload(loader, "NativeCounter") ||
               !strstr(bb_loader_error(loader), "is required by NativeWorker"))) {
        fputs("Loaded dependency could be unloaded\n", stderr);
        ok = 0;
    }
    ok = ok &&
        bb_loader_unload(loader, "NativeWorker") &&
        command(loader, "Main", 44) &&
        bb_loader_unload(loader, "NativeWorker") &&
        bb_loader_unload(loader, "NativeCounter") &&
        command(loader, "Main", 41);
    bb_loader_destroy(loader);
    if (!ok) {
        return 1;
    }
    loader = bb_loader_create(argv[2]);
    if (!loader) {
        perror(argv[2]);
        return 1;
    }
    ok = rejects(loader, "Main", "incompatible interface for NativeCounter.Step");
    bb_loader_destroy(loader);
    return ok ? 0 : 1;
}
