#ifndef BBCP_DARWIN_OCF_H
#define BBCP_DARWIN_OCF_H

#include <stddef.h>

#define BB_OCF_ERROR_SIZE 256

/* Same ASCII module names and subsystem split as the scalar backend. */
int bb_ocf_identifier(const char *name);
int bb_ocf_pack(const char *root, const char *name, const char *library,
                char error[BB_OCF_ERROR_SIZE]);

enum BbOcfResult { BB_OCF_MISSING, BB_OCF_READY, BB_OCF_INVALID };
/* READY returns an owned path to a private temporary file. Unlink and free it
 * after dlopen. MISSING permits fallback to the original native library. */
enum BbOcfResult bb_ocf_extract(const char *root, const char *name, char **image,
                               char error[BB_OCF_ERROR_SIZE]);
#endif
