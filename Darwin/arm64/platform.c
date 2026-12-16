/* OS services for the original CP Kernel, not a second heap manager. */
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include "kernel.h"
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/file.h>
#include <string.h>
#include <sys/stat.h>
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
        if (!bbcp_kernel_register_code(addr, addr+size)) {
            /* A failed loader operation must not leave untracked RX code. */
            if (mprotect(p, (size_t)size, PROT_READ)) abort();
            bbcp_kernel_unregister_code(addr, addr+size);
            return 0;
        }
#ifdef __APPLE__
        sys_icache_invalidate(p, (size_t)size);
#else
        __builtin___clear_cache(p, (char *)p + size);
#endif
    } else bbcp_kernel_unregister_code(addr, addr+size);
    return 1;
}

int bbcp_platform_unmap(long long addr, long long size, int release)
{
    if (!size) return 1;
    if (!valid_range(addr, size)) return 0;
    void *p = (void *)(uintptr_t)addr;
    /* Keep invalidated address ranges reserved if requested. */
    if (release ? munmap(p, (size_t)size)
                : mprotect(p, (size_t)size, PROT_NONE)) return 0;
    bbcp_kernel_unregister_code(addr, addr+size);
    return 1;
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

/* Bounded UTF-16 path conversion shared by the file services. */
static int file_path(long long address, int count, char path[1025])
{
    size_t n=0;
    if (!address || count<1 || count>256) return 0;
    const uint16_t *p=(const uint16_t *)(uintptr_t)address;
    int i;
    for (i=0; i<count && p[i]; ++i) {
        unsigned c=p[i];
        if (c>=0xd800 && c<=0xdbff) {
            if (i+1>=count || p[i+1]<0xdc00 || p[i+1]>0xdfff) return 0;
            c=0x10000+((c-0xd800)<<10)+(p[++i]-0xdc00);
        } else if (c>=0xdc00 && c<=0xdfff) return 0;
        if (c<0x80) path[n++]=(char)c;
        else {
            if (c>=0x10000) {
                path[n++]=(char)(0xf0|(c>>18));
                path[n++]=(char)(0x80|((c>>12)&63));
            } else if (c>=0x800) path[n++]=(char)(0xe0|(c>>12));
            else path[n++]=(char)(0xc0|(c>>6));
            if (c>=0x800) path[n++]=(char)(0x80|((c>>6)&63));
            path[n++]=(char)(0x80|(c&63));
        }
    }
    if (i==count) return 0;
    path[n]=0;
    return 1;
}

int bbcp_platform_open_read(long long address, int count, int *size)
{
    char path[1025];
    if (!size || !file_path(address,count,path) || !*path) return -1;
    *size=0;
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
    if (fd<0) return -1;
    struct stat st;
    if (fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size<0 || st.st_size>INT32_MAX) {
        close(fd); return -1;
    }
    *size=(int)st.st_size;
    return fd;
}

int bbcp_platform_read_at(int fd, int pos, long long address, int count)
{
    if (fd<0 || pos<0 || count<0 || count>INT32_MAX-pos || (!address && count)) return -1;
    unsigned char *p=(unsigned char *)(uintptr_t)address;
    int total=0;
    while (total<count) {
        ssize_t n=pread(fd,p+total,(size_t)(count-total),(off_t)pos+total);
        if (n<0 && errno==EINTR) continue;
        if (n<0) return -1;
        if (!n) break;
        total+=(int)n;
    }
    return total;
}

void bbcp_platform_close_read(int fd)
{
    if (fd>=0) (void)close(fd);
}

/* Map host errno to the portable Files result convention. */
static int files_error(void)
{
    switch (errno) {
    case ENOENT: case ENOTDIR: return 2;
    case EEXIST: return 3;
    case EACCES: case EPERM: case EROFS: return 4;
    case EAGAIN: return 6;
    case ENOMEM: return 80;
    case ENOSPC: case EDQUOT: case EMFILE: case ENFILE: return 81;
    default: return 5;
    }
}

/* Strict UTF-8 decoding for native directory names and generated temp names. */
static int file_name(const char *s, uint16_t *out, int cap)
{
    int n=0;
    while (*s) {
        unsigned c=(unsigned char)*s++, min=0, more=0;
        if (c>=0xf0 && c<=0xf4) { c&=7; more=3; min=0x10000; }
        else if (c>=0xe0 && c<=0xef) { c&=15; more=2; min=0x800; }
        else if (c>=0xc2 && c<=0xdf) { c&=31; more=1; min=0x80; }
        else if (c>=0x80) return 0;
        while (more--) {
            unsigned d=(unsigned char)*s;
            if ((d&0xc0)!=0x80) return 0;
            ++s; c=(c<<6)|(d&63);
        }
        if (c<min || c>0x10ffff || (c>=0xd800 && c<=0xdfff)) return 0;
        if (c>=0x10000) {
            if (n>=cap-2) return 0;
            c-=0x10000; out[n++]=(uint16_t)(0xd800+(c>>10)); c=0xdc00+(c&1023);
        }
        if (n>=cap-1) return 0;
        out[n++]=(uint16_t)c;
    }
    out[n]=0;
    return 1;
}

int bbcp_platform_file_open(long long addr,int count,int shared,int *size)
{
    char path[1025];
    if (!size || !file_path(addr,count,path) || !*path) return -1;
    *size=0;
    int fd=open(path,(shared?O_RDONLY:O_RDWR)|O_CLOEXEC|O_NONBLOCK);
    if (fd<0) return -files_error();
    struct stat st;
    if (fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size<0 || st.st_size>INT32_MAX) {
        close(fd); return -5;
    }
    if (flock(fd,(shared?LOCK_SH:LOCK_EX)|LOCK_NB)) {
        int e=files_error(); close(fd); return -e;
    }
    *size=(int)st.st_size;
    return fd;
}

static int ensure_dir(char *path)
{
    if (!*path) return 0;
    for (char *p=path+1;;++p) {
        if (*p!='/' && *p) continue;
        char c=*p; *p=0;
        struct stat st;
        int r=0;
        if (stat(path,&st)) {
            if (errno!=ENOENT || (mkdir(path,0777) && errno!=EEXIST)) r=files_error();
            else if (stat(path,&st) || !S_ISDIR(st.st_mode)) r=5;
        } else if (!S_ISDIR(st.st_mode)) r=3;
        *p=c;
        if (r || !c) return r;
    }
}

/* Named temporary in the destination directory; anonymous Temp uses /tmp.
 * Register publishes using rename, or link/unlink for no-replace mode. */
int bbcp_platform_file_new(long long addr,int count,long long out,int cap,int anonymous)
{
    char path[1025];
    if (!out || cap<1 || cap>256 || !file_path(addr,count,path)) return -1;
    if (anonymous) strcpy(path,"/tmp");
    else {
        int r=ensure_dir(path);
        if (r) return -r;
    }
    size_t n=strlen(path);
    const char *suffix=n&&path[n-1]!='/'?"/.bbcp-XXXXXX":".bbcp-XXXXXX";
    if (n+strlen(suffix)>=sizeof path) return -1;
    strcat(path,suffix);
    int fd=mkstemp(path);
    if (fd<0) return -files_error();
    if (fcntl(fd,F_SETFD,FD_CLOEXEC)<0 || !file_name(path,(uint16_t *)(uintptr_t)out,cap)) {
        close(fd); unlink(path); return -5;
    }
    if (anonymous) {
        if (unlink(path)) { close(fd); return -5; }
        *(uint16_t *)(uintptr_t)out=0;
    }
    return fd;
}

int bbcp_platform_file_write(int fd,int pos,long long address,int count)
{
    if (fd<0 || pos<0 || count<0 || count>INT32_MAX-pos || (!address && count)) return -1;
    const unsigned char *p=(const unsigned char *)(uintptr_t)address;
    int total=0;
    while (total<count) {
        ssize_t n=pwrite(fd,p+total,(size_t)(count-total),(off_t)pos+total);
        if (n<0 && errno==EINTR) continue;
        if (n<=0) return -1;
        total+=(int)n;
    }
    return total;
}

int bbcp_platform_file_sync(int fd)
{
    int r;
    do { r=fsync(fd); } while (r && errno==EINTR);
    return r?files_error():0;
}

int bbcp_platform_file_delete(long long addr,int count)
{
    char path[1025];
    if (!file_path(addr,count,path) || !*path) return 1;
    return unlink(path)?files_error():0;
}

int bbcp_platform_file_move(long long a,int ac,long long b,int bc,int ask)
{
    char from[1025],to[1025];
    if (!file_path(a,ac,from) || !file_path(b,bc,to) || !*from || !*to) return 1;
    if (!strcmp(from,to)) return 0;
    if (ask) {
        /* Files.ask requests retry/cancel on errors, not confirmation of
           ordinary replacement. Bootstrap has no UI; return real errors. */
        struct stat st;
        if (!lstat(to,&st)) {
            if (!S_ISREG(st.st_mode)) return 3;
            if (!(st.st_mode & (S_IWUSR|S_IWGRP|S_IWOTH))) return 4;
            if (access(to,W_OK)) return files_error();
            return rename(from,to)?files_error():0;
        }
        if (errno!=ENOENT) return files_error();
        /* Do not clobber a destination created concurrently. */
        if (link(from,to)) return files_error();
        if (unlink(from)) { int e=files_error(); unlink(to); return e; }
        return 0;
    }
    return rename(from,to)?files_error():0;
}

int bbcp_platform_file_same(long long a,int ac,long long b,int bc)
{
    char from[1025],to[1025];
    struct stat x,y;
    if (!file_path(a,ac,from) || !file_path(b,bc,to)) return 0;
    if (!strcmp(from,to)) return 1;
    return !stat(from,&x) && !stat(to,&y) && x.st_dev==y.st_dev && x.st_ino==y.st_ino;
}

long long bbcp_platform_dir_open(long long addr,int count)
{
    char path[1025];
    if (!file_path(addr,count,path)) return 0;
    return (long long)(uintptr_t)opendir(*path?path:".");
}

/* info = length, attrs, year, month, day, hour, minute, second.
 * Returns 1 regular file, 2 directory, 0 end, -1 error. */
int bbcp_platform_dir_next(long long handle,long long name,int cap,long long info)
{
    DIR *d=(DIR *)(uintptr_t)handle;
    if (!d || !name || !info || cap<1 || cap>256) return -1;
    for (;;) {
        errno=0;
        struct dirent *e=readdir(d);
        if (!e) return errno?-1:0;
        if (!strcmp(e->d_name,".") || !strcmp(e->d_name,"..") ||
            !strncmp(e->d_name,".bbcp-",6)) continue;
        struct stat st;
        if (fstatat(dirfd(d),e->d_name,&st,0)) continue;
        if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode)) continue;
        if (S_ISREG(st.st_mode) && (st.st_size<0 || st.st_size>INT32_MAX)) continue;
        if (!file_name(e->d_name,(uint16_t *)(uintptr_t)name,cap)) continue;
        int32_t *v=(int32_t *)(uintptr_t)info;
        v[0]=S_ISDIR(st.st_mode)?0:(int32_t)st.st_size;
        v[1]=(!(st.st_mode&S_IWUSR)?1:0)|(e->d_name[0]=='.'?2:0);
        struct tm tm;
        memset(v+2,0,6*sizeof *v);
        if (localtime_r(&st.st_mtime,&tm)) {
            v[2]=tm.tm_year+1900; v[3]=tm.tm_mon+1; v[4]=tm.tm_mday;
            v[5]=tm.tm_hour; v[6]=tm.tm_min; v[7]=tm.tm_sec;
        }
        return S_ISDIR(st.st_mode)?2:1;
    }
}

void bbcp_platform_dir_close(long long handle)
{
    if (handle) closedir((DIR *)(uintptr_t)handle);
}
