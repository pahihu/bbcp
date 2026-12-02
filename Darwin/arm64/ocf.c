#define _POSIX_C_SOURCE 200809L
#include "ocf.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* DevCPM.OFtag, followed by a target distinct from CPV processor numbers. */
#define OCF_MAGIC UINT32_C(0x6f4f4346)
#define DARWIN_ARM64 UINT32_C(0x34365241) /* AR64 */
#define LINUX_DLOPEN UINT32_C(0x31464c45) /* ELF1, for host tests */
enum { version = 1, header_size = 24, name_limit = 255 };

static int upper(unsigned char ch)
{
    return ch >= 'A' && ch <= 'Z';
}

static int letter(unsigned char ch)
{
    return upper(ch) || (ch >= 'a' && ch <= 'z');
}

int bb_ocf_identifier(const char *name)
{
    if (!name || !letter((unsigned char)name[0])) {
        return 0;
    }
    for (size_t i = 1; name[i]; ++i) {
        unsigned char ch = (unsigned char)name[i];
        if (i == name_limit || (!letter(ch) && !(ch >= '0' && ch <= '9') && ch != '_')) {
            return 0;
        }
    }
    return 1;
}

static char *ocf_path(const char *root, const char *name)
{
    size_t split = 1;
    while (name[split] && !(upper((unsigned char)name[split]) &&
                            !upper((unsigned char)name[split - 1]))) {
        ++split;
    }
    const char *subsystem = name[split] ? name : "System";
    const char *tail = name[split] ? name + split : name;
    size_t subsystem_size = name[split] ? split : strlen(subsystem);
    size_t length = strlen(root) + subsystem_size + strlen(tail) + sizeof "//Code/.ocf";
    char *path = malloc(length);
    if (path) {
        snprintf(path, length, "%s/%.*s/Code/%s.ocf", root, (int)subsystem_size, subsystem, tail);
    }
    return path;
}

static uint32_t get32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put32(unsigned char *p, uint32_t n)
{
    for (unsigned i = 0; i != 4; ++i) {
        p[i] = (unsigned char)(n >> (8 * i));
    }
}

static uint32_t host_target(void)
{
#ifdef __APPLE__
    return DARWIN_ARM64;
#else
    return LINUX_DLOPEN;
#endif
}

static uint32_t image_target(FILE *file, uint32_t length)
{
    unsigned char head[64];
    if (length < sizeof head) {
        return 0;
    }
    off_t pos = ftello(file);
    if (pos == -1 || fread(head, 1, sizeof head, file) != sizeof head ||
        fseeko(file, pos, SEEK_SET) != 0) {
        return 0;
    }
    if (get32(head) == UINT32_C(0xfeedfacf) &&
        get32(head + 4) == UINT32_C(0x0100000c) && get32(head + 12) == 6) {
        return DARWIN_ARM64;
    }
#ifndef __APPLE__
#if defined(__aarch64__)
    const unsigned machine = 183;
#elif defined(__x86_64__)
    const unsigned machine = 62;
#else
#error The ELF test carrier supports only AArch64 and x86-64.
#endif
    if (memcmp(head, "\177ELF\2\1\1", 7) == 0 &&
        head[16] == 3 && head[17] == 0 && head[18] == machine && head[19] == 0) {
        return LINUX_DLOPEN;
    }
#endif
    return 0;
}

static off_t regular_size(FILE *file)
{
    struct stat s;
    if (fstat(fileno(file), &s) != 0) {
        return -1;
    }
    if (!S_ISREG(s.st_mode)) {
        errno = EINVAL;
        return -1;
    }
    return s.st_size;
}

static int copy_image(FILE *source, FILE *target, uint32_t length)
{
    unsigned char block[16384];
    while (length) {
        size_t n = length < sizeof block ? length : sizeof block;
        if (fread(block, 1, n, source) != n || fwrite(block, 1, n, target) != n) {
            return 0;
        }
        length -= (uint32_t)n;
    }
    return fgetc(source) == EOF && !ferror(source);
}

static FILE *temporary(char *path)
{
    int fd = mkstemp(path);
    if (fd < 0) {
        return NULL;
    }
    FILE *target = fdopen(fd, "wb");
    if (!target) {
        int error = errno;
        close(fd);
        unlink(path);
        errno = error;
    }
    return target;
}

static int prepare_dirs(char *path, size_t root_length)
{
    for (char *p = path + root_length + 1; *p; ++p) {
        if (*p == '/') {
            *p = 0;
            int ok = mkdir(path, 0777) == 0 || errno == EEXIST;
            *p = '/';
            if (!ok) {
                return 0;
            }
        }
    }
    return 1;
}

int bb_ocf_pack(const char *root, const char *name, const char *library,
                char error[BB_OCF_ERROR_SIZE])
{
    if (!root || !*root) {
        snprintf(error, BB_OCF_ERROR_SIZE, "Expected an existing output directory");
        return 0;
    }
    if (!bb_ocf_identifier(name)) {
        snprintf(error, BB_OCF_ERROR_SIZE, "Invalid module name");
        return 0;
    }
    FILE *source = fopen(library, "rb");
    if (!source) {
        snprintf(error, BB_OCF_ERROR_SIZE, "%s: %s", library, strerror(errno));
        return 0;
    }
    off_t length = regular_size(source);
    uint32_t platform = length > 0 && length <= INT32_MAX
        ? image_target(source, (uint32_t)length) : 0;
    if (!platform) {
        snprintf(error, BB_OCF_ERROR_SIZE, "%s: expected a native shared library", library);
        fclose(source);
        return 0;
    }

    char *path = ocf_path(root, name);
    char *staging = path ? malloc(strlen(path) + sizeof ".XXXXXX") : NULL;
    if (!staging || !prepare_dirs(path, strlen(root))) {
        snprintf(error, BB_OCF_ERROR_SIZE, "%s: %s", root, strerror(errno));
        free(staging);
        free(path);
        fclose(source);
        return 0;
    }
    sprintf(staging, "%s.XXXXXX", path);
    FILE *target = temporary(staging);
    int ok = 0;
    if (target) {
        unsigned char header[header_size];
        size_t namesize = strlen(name);
        put32(header, OCF_MAGIC);
        put32(header + 4, platform);
        put32(header + 8, version);
        put32(header + 12, (uint32_t)namesize);
        put32(header + 16, (uint32_t)length);
        put32(header + 20, 0);
        ok = fwrite(header, 1, sizeof header, target) == sizeof header &&
             fwrite(name, 1, namesize, target) == namesize &&
             copy_image(source, target, (uint32_t)length);
        if (fclose(target) != 0) {
            ok = 0;
        }
        if (ok) {
            ok = rename(staging, path) == 0;
        } else {
            errno = EIO;
        }
        if (!ok) {
            int failure = errno;
            unlink(staging);
            errno = failure;
        }
    }
    if (!ok) {
        snprintf(error, BB_OCF_ERROR_SIZE, "%s: %s", path, strerror(errno));
    }
    free(staging);
    free(path);
    fclose(source);
    return ok;
}

static const char *read_header(FILE *source, const char *name, uint32_t *length)
{
    unsigned char header[header_size];
    size_t count = fread(header, 1, sizeof header, source);
    if (count < 8 || get32(header) != OCF_MAGIC) {
        return "Invalid OCF signature";
    }
    if (get32(header + 4) != host_target()) {
        switch (get32(header + 4)) {
        case 10: return "Legacy i386 OCF requires recompilation for ARM64";
        case 12: return "Legacy AMD64 OCF requires recompilation for ARM64";
        default: return "OCF target does not match this host";
        }
    }
    if (count != sizeof header || get32(header + 8) != version || get32(header + 20) != 0) {
        return "Invalid native OCF header";
    }
    uint32_t namesize = get32(header + 12);
    *length = get32(header + 16);
    char actual[name_limit];
    if (namesize != strlen(name) || namesize > sizeof actual ||
        *length > INT32_MAX ||
        regular_size(source) != (off_t)header_size + namesize + *length ||
        fread(actual, 1, namesize, source) != namesize ||
        memcmp(actual, name, namesize) != 0) {
        return "Invalid native OCF name or size";
    }
    return image_target(source, *length) == host_target() ? NULL : "Invalid native OCF image";
}

enum BbOcfResult bb_ocf_extract(const char *root, const char *name, char **image,
                               char error[BB_OCF_ERROR_SIZE])
{
    *image = NULL;
    char *path = ocf_path(root, name);
    if (!path) {
        snprintf(error, BB_OCF_ERROR_SIZE, "Out of memory");
        return BB_OCF_INVALID;
    }
    FILE *source = fopen(path, "rb");
    int open_error = errno;
    free(path);
    if (!source) {
        if (open_error == ENOENT) {
            return BB_OCF_MISSING;
        }
        snprintf(error, BB_OCF_ERROR_SIZE, "%s", strerror(open_error));
        return BB_OCF_INVALID;
    }

    uint32_t length;
    const char *problem = read_header(source, name, &length);
    if (problem) {
        snprintf(error, BB_OCF_ERROR_SIZE, "%s", problem);
        fclose(source);
        return BB_OCF_INVALID;
    }

    const char *dir = getenv("TMPDIR");
    if (!dir || !*dir) {
        dir = "/tmp";
    }
    char *staging = malloc(strlen(dir) + sizeof "/bbcp-ocf.XXXXXX");
    FILE *target = NULL;
    if (staging) {
        sprintf(staging, "%s/bbcp-ocf.XXXXXX", dir);
        target = temporary(staging);
    }
    int staged = target != NULL;
    int ok = staged && copy_image(source, target, length);
    int failure = staged ? EIO : errno;
    if (staged && fclose(target) != 0) {
        failure = errno;
        ok = 0;
    }
    fclose(source);
    if (!ok) {
        if (staged) {
            unlink(staging);
        }
        free(staging);
        snprintf(error, BB_OCF_ERROR_SIZE, "Could not stage OCF image: %s", strerror(failure));
        return BB_OCF_INVALID;
    }
    *image = staging;
    return BB_OCF_READY;
}
