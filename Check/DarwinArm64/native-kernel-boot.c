/* Test-only Linux AArch64 fixed-address bootstrap witness, not a Darwin loader. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "kernel.h"

struct segment { uintptr_t address; size_t size; const unsigned char *data; int executable; };
struct foreign_fix { uintptr_t address; const char *name; };
#include "image.h"

struct boot_info { uint64_t mod_list, argv; int32_t argc; };
_Static_assert(offsetof(struct boot_info, argc) == 16, "original BootInfo ABI");

static void setptr(uintptr_t address, uint64_t value)
{
    memcpy((void *)address, &value, sizeof value);
}

static void init(uintptr_t address, const char *name)
{
    fprintf(stderr, "Entering %s\n", name);
    ((void (*)(void))address)();
    fprintf(stderr, "Returned from %s\n", name);
}

int main(void)
{
    for (size_t i=0; i<sizeof segments/sizeof *segments; ++i) {
        const struct segment *s=&segments[i];
        void *address=mmap((void *)s->address,s->size,PROT_READ|PROT_WRITE,
                           MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
        assert(address==(void *)s->address);
        memcpy(address,s->data,s->size);
    }
    for (size_t i=0; i<sizeof foreign_fixes/sizeof *foreign_fixes; ++i) {
        long long addr=bbcp_bootstrap_symbol("$bbcp-kernel",foreign_fixes[i].name);
        assert(addr);
        setptr(foreign_fixes[i].address,(uint64_t)addr);
    }
    /* Original Module.next and opts fields. The test invokes bodies itself
       in dependency order, so mark the static modules initialized. */
    setptr(NATIVEHEAP_DESC,DARWINPLATFORM_DESC);
    setptr(DARWINPLATFORM_DESC,DARWINPLATFORMHOOKS_DESC);
    setptr(DARWINPLATFORMHOOKS_DESC,KERNEL_DESC);
    for (size_t i=0; i<4; ++i) {
        uintptr_t desc=(uintptr_t[]){KERNEL_DESC,DARWINPLATFORMHOOKS_DESC,DARWINPLATFORM_DESC,NATIVEHEAP_DESC}[i];
        uint32_t opts;
        memcpy(&opts,(void *)(desc+8),4);
        opts|=1u<<16;
        memcpy((void *)(desc+8),&opts,4);
    }
    /* Match the original import reference counts for the linked image. */
    for (size_t i=0; i<4; ++i) {
        uintptr_t desc=(uintptr_t[]){KERNEL_DESC,DARWINPLATFORMHOOKS_DESC,DARWINPLATFORM_DESC,NATIVEHEAP_DESC}[i];
        uint32_t count;
        uintptr_t imports;
        memcpy(&count,(void *)(desc+56),4);
        memcpy(&imports,(void *)(desc+136),8);
        for (uint32_t j=0;j<count;++j) {
            uintptr_t target;
            memcpy(&target,(void *)(imports+8*j),8);
            if (target) ++*(int32_t *)(target+12);
        }
    }
    struct boot_info info={NATIVEHEAP_DESC,0,0};
    setptr(KERNEL_BOOTINFO,(uintptr_t)&info);
    for (size_t i=0; i<sizeof segments/sizeof *segments; ++i)
        if (segments[i].executable) {
            size_t page=(size_t)bbcp_platform_page_size();
            assert(page && !(page&(page-1)));
            assert(bbcp_platform_protect(segments[i].address, (segments[i].size+page-1)&~(page-1),1));
        }
    init(KERNEL_CODE,"Kernel");
    assert(*(uint64_t *)KERNEL_MODLIST==NATIVEHEAP_DESC);
    init(DARWINPLATFORMHOOKS_CODE,"DarwinPlatformHooks");
    init(DARWINPLATFORM_CODE,"DarwinPlatform");
    init(NATIVEHEAP_CODE,"NativeHeap");
    fprintf(stderr,"Entering NativeHeap.Main\n");
    assert(((int (*)(void))NATIVEHEAP_MAIN)()==37);
    fprintf(stderr,"Native record and array allocation, collection OK\n");
    for (int i=0;i<4;i++) init(KERNEL_COLLECT,"Kernel.Collect");
    assert(((int (*)(void))NATIVEHEAP_FINALIZED)()==1);
    fprintf(stderr,"Finalized exactly once\n");
    ((void (*)(uintptr_t))KERNEL_UNLOADMOD)(NATIVEHEAP_DESC);
    assert(*(int32_t *)(NATIVEHEAP_DESC+12)==-1);
    assert(*(uint64_t *)(NATIVEHEAP_DESC+80)==0);
    fprintf(stderr,"Linked module logically unloaded by original Kernel\n");
    return 0;
}
