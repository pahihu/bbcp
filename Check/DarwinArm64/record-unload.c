#include "loader.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        return 2;
    }
    BbLoader *loader = bb_loader_create(argv[1]);
    if (!loader) {
        perror("bb_loader_create");
        return 2;
    }
    int result = 0;
    int ok = bb_loader_call(loader, "UseModel", "Main", &result) && result == 37
        && !bb_loader_unload(loader, "UseModel")
        && strstr(bb_loader_error(loader), "owns types of allocated records")
        && bb_loader_call(loader, "UseModel", "Main", &result) && result == 37;
    if (!ok) {
        fprintf(stderr, "Record type owner did not remain loaded: %s\n", bb_loader_error(loader));
    }
    bb_loader_destroy(loader);
    return ok ? 0 : 1;
}
