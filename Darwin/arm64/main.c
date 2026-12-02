#include "loader.h"

#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "Usage: %s module-directory module command\n", argv[0]);
        return 1;
    }
    BbLoader *loader = bb_loader_create(argv[1]);
    if (!loader) {
        perror(argv[1]);
        return 1;
    }
    int result;
    if (!bb_loader_call(loader, argv[2], argv[3], &result)) {
        fprintf(stderr, "%s\n", bb_loader_error(loader));
        result = 1;
    }
    bb_loader_destroy(loader);
    return result;
}
