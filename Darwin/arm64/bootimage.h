#ifndef BBCP_BOOTIMAGE_H
#define BBCP_BOOTIMAGE_H
#include <stddef.h>
#include <stdint.h>

struct segment { uintptr_t offset; size_t size; const unsigned char *data; int executable; };
struct boot_module { uintptr_t desc, code; const char *name; };
struct foreign_fix { uintptr_t offset; const char *name; };

/* Returns an OS-selected base, or zero. No executable writable mapping remains. */
uintptr_t bbcp_boot_image(size_t size, const struct segment *segments, size_t count,
                         const uintptr_t *internal, size_t ninternal,
                         const struct foreign_fix *foreign, size_t nforeign);
#endif
