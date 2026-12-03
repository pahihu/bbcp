/* OS services for the original CP Kernel, not a second heap manager. */
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include "kernel.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <libkern/OSCacheControl.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#endif

int bbcp_platform_page_size(void)
{
    long n = sysconf(_SC_PAGESIZE);
    return n > 0 && n <= INT32_MAX ? (int)n : 0;
}

long long bbcp_platform_map(long long size)
{
    if (size <= 0 || (uint64_t)size > SIZE_MAX) return 0;
    void *p = mmap(NULL, (size_t)size, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANON, -1, 0);
    return p == MAP_FAILED ? 0 : (long long)(uintptr_t)p;
}

static int valid_range(long long addr, long long size)
{
    int page = bbcp_platform_page_size();
    return page > 0 && addr > 0 && size > 0 &&
        addr % page == 0 && size % page == 0 && size <= INT64_MAX - addr;
}

int bbcp_platform_protect(long long addr, long long size, int executable)
{
    if (!size) return 1;
    if (!valid_range(addr, size) || (executable != 0 && executable != 1)) return 0;
    void *p = (void *)(uintptr_t)addr;
    if (mprotect(p, (size_t)size, PROT_READ | (executable ? PROT_EXEC : 0))) return 0;
    if (executable) {
#ifdef __APPLE__
        sys_icache_invalidate(p, (size_t)size);
#else
        __builtin___clear_cache(p, (char *)p + size);
#endif
    }
    return 1;
}

int bbcp_platform_unmap(long long addr, long long size, int release)
{
    if (!size) return 1;
    if (!valid_range(addr, size)) return 0;
    void *p = (void *)(uintptr_t)addr;
    /* Keep invalidated address ranges reserved if requested. */
    return (release ? munmap(p, (size_t)size)
                    : mprotect(p, (size_t)size, PROT_NONE)) == 0;
}

/* Inclusive endpoints, matching Kernel.IsReadable. No speculative reads. */
int bbcp_platform_readable(long long from, long long to)
{
    if (from <= 0 || to < from || to == INT64_MAX) return 0;
    uint64_t cur = (uint64_t)from, end = (uint64_t)to + 1;
#ifdef __APPLE__
    while (cur < end) {
        mach_vm_address_t address = cur;
        mach_vm_size_t size = 0;
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t object = MACH_PORT_NULL;
        kern_return_t r = mach_vm_region(mach_task_self(), &address, &size,
            VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &count, &object);
        if (object != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), object);
        if (r != KERN_SUCCESS || address > cur || size > UINT64_MAX-address ||
            address+size <= cur || !(info.protection & VM_PROT_READ)) return 0;
        cur = address + size;
    }
    return 1;
#elif defined(__linux__)
    FILE *maps = fopen("/proc/self/maps", "r");
    if (!maps) return 0;
    char line[512], mode[5];
    unsigned long long lo, hi;
    while (cur < end && fgets(line, sizeof line, maps)) {
        if (sscanf(line, "%llx-%llx %4s", &lo, &hi, mode) != 3 || hi <= cur) continue;
        if (lo > cur || mode[0] != 'r') break;
        cur = hi;
    }
    fclose(maps);
    return cur >= end;
#else
    return 0;
#endif
}

long long bbcp_platform_time(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return -1;
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

int bbcp_platform_load_time(long long address)
{
    if (!address) return 0;
    time_t now = time(NULL);
    struct tm t;
    if (now == (time_t)-1 || !localtime_r(&now, &t)) return 0;
    int16_t *out = (int16_t *)(uintptr_t)address;
    out[0] = (int16_t)(t.tm_year + 1900); out[1] = (int16_t)(t.tm_mon + 1);
    out[2] = (int16_t)t.tm_mday; out[3] = (int16_t)t.tm_hour;
    out[4] = (int16_t)t.tm_min; out[5] = (int16_t)t.tm_sec;
    return 1;
}

void bbcp_platform_string(long long address, int count)
{
    if (!address || count <= 0) return;
    const uint16_t *p = (const uint16_t *)(uintptr_t)address;
    for (int i = 0; i < count && p[i]; ++i) {
        unsigned c = p[i];
        if (c >= 0xd800 && c <= 0xdbff && i+1 < count &&
            p[i+1] >= 0xdc00 && p[i+1] <= 0xdfff)
            c = 0x10000 + ((c-0xd800)<<10) + (p[++i]-0xdc00);
        else if (c >= 0xd800 && c <= 0xdfff) c = 0xfffd;
        if (c < 0x80) fputc((int)c, stderr);
        else {
            if (c >= 0x10000) {
                fputc(0xf0 | (c>>18), stderr);
                fputc(0x80 | ((c>>12)&63), stderr);
            } else if (c >= 0x800) fputc(0xe0 | (c>>12), stderr);
            else fputc(0xc0 | (c>>6), stderr);
            if (c >= 0x800) fputc(0x80 | ((c>>6)&63), stderr);
            fputc(0x80 | (c&63), stderr);
        }
    }
    fflush(stderr);
}

void bbcp_platform_ln(void) { fputc('\n', stderr); fflush(stderr); }
_Noreturn void bbcp_platform_exit(int code) { exit(code); }
