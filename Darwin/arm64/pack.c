#include "ocf.h"
#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "Usage: %s output-root module-name native-library\n", argv[0]);
        return 1;
    }
    char error[BB_OCF_ERROR_SIZE];
    if (!bb_ocf_pack(argv[1], argv[2], argv[3], error)) {
        fprintf(stderr, "%s\n", error);
        return 1;
    }
    return 0;
}
