#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include "bootimage.h"
#include "kernel.h"
#include <string.h>
#include <sys/mman.h>

static int contains(const struct segment *s, size_t n, uintptr_t off, size_t bytes)
{
    for (size_t i=0; i<n; ++i)
        if (off >= s[i].offset && off-s[i].offset <= s[i].size &&
            bytes <= s[i].size-(off-s[i].offset)) return 1;
    return 0;
}

uintptr_t bbcp_boot_image(size_t size, const struct segment *s, size_t n,
                         const uintptr_t *internal, size_t ni,
                         const struct foreign_fix *foreign, size_t nf)
{
    int page=bbcp_platform_page_size();
    if (page<=0 || !size || size%(size_t)page || size>INT64_MAX) return 0;
    size_t mask=(size_t)page-1;
    if ((page & (page-1))) return 0;
    for (size_t i=0; i<n; ++i) {
        if (!s[i].size || !s[i].data || s[i].offset&mask ||
            s[i].offset>=size || s[i].size>size-s[i].offset ||
            s[i].size>SIZE_MAX-mask) return 0;
        size_t end=s[i].offset+((s[i].size+mask)&~mask);
        if (end>size) return 0;
        for (size_t j=0; j<i; ++j) {
            size_t other=s[j].offset+((s[j].size+mask)&~mask);
            if (s[i].offset<other && s[j].offset<end) return 0;
        }
    }
    void *p=mmap(NULL,size,PROT_NONE,MAP_PRIVATE|MAP_ANON,-1,0);
    if (p==MAP_FAILED) return 0;
    uintptr_t base=(uintptr_t)p;
    for (size_t i=0; i<n; ++i) {
        void *addr=(void *)(base+s[i].offset);
        if (mprotect(addr,(s[i].size+mask)&~mask,PROT_READ|PROT_WRITE)) goto fail;
        memcpy(addr,s[i].data,s[i].size);
    }
    for (size_t i=0; i<ni; ++i) {
        uintptr_t target;
        if (!contains(s,n,internal[i],sizeof target)) goto fail;
        void *site=(void *)(base+internal[i]);
        memcpy(&target,site,sizeof target);
        if (!contains(s,n,target,0)) goto fail;
        target+=base;
        memcpy(site,&target,sizeof target);
    }
    for (size_t i=0; i<nf; ++i) {
        if (!contains(s,n,foreign[i].offset,sizeof(uintptr_t))) goto fail;
        uintptr_t value=(uintptr_t)bbcp_bootstrap_symbol("$bbcp-kernel",foreign[i].name);
        if (!value) goto fail;
        memcpy((void *)(base+foreign[i].offset),&value,sizeof value);
    }
    for (size_t i=0; i<n; ++i)
        if (s[i].executable &&
            !bbcp_platform_protect(base+s[i].offset,(s[i].size+mask)&~mask,1)) goto fail;
    return base;
fail:
    munmap(p,size);
    return 0;
}
