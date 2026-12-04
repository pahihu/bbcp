/* Execute the original Kernel using the relocatable bootstrap image. */
#define _GNU_SOURCE
#undef NDEBUG
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "kernel.h"

#include "bootimage.h"
static uintptr_t image_base;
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

#ifdef DARWINBOOTFILES_CODE
static uint64_t load(const uint16_t *name, int len)
{
    return ((uint64_t (*)(const uint16_t *,int))KERNEL_THISMOD)(name,len);
}
static uintptr_t object(uintptr_t mod,const uint16_t *name,int len)
{
    uintptr_t obj=((uintptr_t (*)(uintptr_t,const uint16_t *,int))KERNEL_THISOBJECT)(mod,name,len);
    assert(obj);
    return obj;
}
static int variable(uintptr_t mod,const uint16_t *name,int len)
{
    uintptr_t obj=object(mod,name,len);
    assert((*(int32_t *)(obj+8)&15)==3);
    return *(int32_t *)(*(uintptr_t *)(mod+112)+*(int32_t *)(obj+4));
}
static int result(uintptr_t mod)
{
    static const uint16_t name[]={'r','e','s','u','l','t',0};
    return variable(mod,name,7);
}
static void command(uintptr_t mod,const uint16_t *name,int len)
{
    uintptr_t obj=object(mod,name,len);
    assert((*(int32_t *)(obj+8)&15)==4);
    uintptr_t code=*(uintptr_t *)(mod+104)+*(int32_t *)(obj+4);
    ((void (*)(void))code)();
}
static int loader_result(void)
{
    int r; uint16_t a[256],b[256],c[256];
    ((void (*)(int*,uint16_t*,int,uint16_t*,int,uint16_t*,int))KERNEL_GETLOADERRESULT)(&r,a,256,b,256,c,256);
    return r;
}
static void dynamic_test(void)
{
    static const uint16_t dyn[]={'N','a','t','i','v','e','D','y','n',0};
    static const uint16_t dep[]={'N','a','t','i','v','e','D','e','p',0};
    static const uint16_t bad[]={'N','a','t','i','v','e','B','a','d',0};
    static const uint16_t truncated[]={'N','a','t','i','v','e','T','r','u','n','c','a','t','e','d',0};
    static const uint16_t leb[]={'N','a','t','i','v','e','L','e','b',0};
    static const uint16_t fix[]={'N','a','t','i','v','e','F','i','x',0};
    static const uint16_t missing[]={'N','a','t','i','v','e','M','i','s','s','i','n','g',0};
    assert(!load(bad,10) && loader_result()==2);
    assert(!load(truncated,16) && loader_result()==2);
    assert(!load(missing,14) && loader_result()==1);
    assert(!load(leb,10) && loader_result()==2);
    assert(!load(fix,10) && loader_result()==2);
    fprintf(stderr,"Missing, truncated, wrong-processor, malformed number and bad fixup OCF rejected\n");
    fprintf(stderr,"Loading NativeDyn through original StdLoader\n");
    uintptr_t d=load(dyn,10);
    if (!d) {
        int r; uint16_t a[256],b[256],c[256];
        ((void (*)(int*,uint16_t*,int,uint16_t*,int,uint16_t*,int))KERNEL_GETLOADERRESULT)(&r,a,256,b,256,c,256);
        fprintf(stderr,"Load result %d\n",r);
        for(int i=0;a[i];i++) fputc(a[i],stderr);
        fputc(' ',stderr);
        for(int i=0;b[i];i++) fputc(b[i],stderr);
        fputc(' ',stderr);
        for(int i=0;c[i];i++) fputc(c[i],stderr);
        fputc('\n',stderr);
    }
    assert(d && result(d)==37);
    uintptr_t p=load(dep,10); assert(p && *(int32_t *)(p+12)==1);
    assert(load(dyn,10)==d);
    static const uint16_t drop[]={'D','r','o','p',0};
    static const uint16_t finalized[]={'f','i','n','a','l','i','z','e','d',0};
    static const uint16_t closed[]={'c','l','o','s','e','d',0};
    assert(variable(p,finalized,10)==0);
    command(d,drop,5);
    for(int i=0;i<4;i++) ((void (*)(void))KERNEL_COLLECT)();
    assert(variable(p,finalized,10)==1);
    ((void (*)(uintptr_t))KERNEL_UNLOADMOD)(p);
    assert(*(int32_t *)(p+12)==1);
    uintptr_t code=*(uintptr_t *)(d+80), data=*(uintptr_t *)(d+88), meta=*(uintptr_t *)(d+96);
    assert(bbcp_platform_readable(code,code+3));
    ((void (*)(uintptr_t))KERNEL_UNLOADMOD)(d);
    assert(*(int32_t *)(d+12)==-1 && !bbcp_platform_readable(code,code+3));
    assert(data && !bbcp_platform_readable(data,data));
    assert(meta && !bbcp_platform_readable(meta,meta));
    assert(*(int32_t *)(p+12)==0);
    assert(variable(p,closed,7)==1 && variable(p,finalized,10)==1);
    ((void (*)(uintptr_t))KERNEL_UNLOADMOD)(p);
    assert(*(int32_t *)(p+12)==-1);
    uintptr_t again=load(dyn,10);
    assert(again && again!=d && result(again)==37);
    uintptr_t again_dep=load(dep,10); assert(again_dep && again_dep!=p);
    assert(variable(again_dep,finalized,10)==0 && variable(again_dep,closed,7)==0);
    command(again,drop,5);
    for(int i=0;i<4;i++) ((void (*)(void))KERNEL_COLLECT)();
    assert(variable(again_dep,finalized,10)==1);
    ((void (*)(uintptr_t))KERNEL_UNLOADMOD)(again);
    ((void (*)(uintptr_t))KERNEL_UNLOADMOD)(again_dep);
    assert(*(int32_t *)(again+12)==-1 && *(int32_t *)(again_dep+12)==-1);
    fprintf(stderr,"Dynamic load, foreign binding, finalization, import counts, physical memory release and reload: OK\n");
}
#endif

int main(int argc, char **argv)
{
    image_base=bbcp_boot_image(IMAGE_SIZE,segments,sizeof segments/sizeof *segments,
        internal_fixes,sizeof internal_fixes/sizeof *internal_fixes,
        foreign_fixes,sizeof foreign_fixes/sizeof *foreign_fixes);
    assert(image_base);
    /* Two simultaneous mappings force different bases even without OS ASLR. */
    uintptr_t second=bbcp_boot_image(IMAGE_SIZE,segments,sizeof segments/sizeof *segments,
        internal_fixes,sizeof internal_fixes/sizeof *internal_fixes,
        foreign_fixes,sizeof foreign_fixes/sizeof *foreign_fixes);
    assert(second && second!=image_base);
    for (size_t i=0;i<sizeof internal_fixes/sizeof *internal_fixes;++i) {
        uintptr_t a,b;
        memcpy(&a,(void *)(image_base+internal_fixes[i]),sizeof a);
        memcpy(&b,(void *)(second+internal_fixes[i]),sizeof b);
        assert(a-image_base==b-second);
    }
    assert(munmap((void *)second,IMAGE_SIZE)==0);
    fprintf(stderr,"Independent image rebasing verified\n");
    fprintf(stderr,"Bootstrap image base: %p\n",(void *)image_base);
    /* Original Module.next and opts fields. The test invokes bodies itself
       in dependency order, so mark the static modules initialized. */
    #ifdef DARWINBOOTFILES_CODE
    assert(argc==2 && chdir(argv[1])==0);
    setptr(STDLOADER_DESC,DARWINBOOTFILES_DESC);
    setptr(DARWINBOOTFILES_DESC,FILES_DESC);
    setptr(FILES_DESC,NATIVEHEAP_DESC);
    uintptr_t descs[]={KERNEL_DESC,DARWINPLATFORMHOOKS_DESC,DARWINPLATFORM_DESC,NATIVEHEAP_DESC,FILES_DESC,DARWINBOOTFILES_DESC,STDLOADER_DESC};
    uintptr_t head=STDLOADER_DESC;
#else
    (void)argc; (void)argv;
    uintptr_t descs[]={KERNEL_DESC,DARWINPLATFORMHOOKS_DESC,DARWINPLATFORM_DESC,NATIVEHEAP_DESC};
    uintptr_t head=NATIVEHEAP_DESC;
#endif
    setptr(NATIVEHEAP_DESC,DARWINPLATFORM_DESC);
    setptr(DARWINPLATFORM_DESC,DARWINPLATFORMHOOKS_DESC);
    setptr(DARWINPLATFORMHOOKS_DESC,KERNEL_DESC);
    for (size_t i=0; i<sizeof descs/sizeof *descs; ++i) {
        uintptr_t desc=descs[i];
        uint32_t opts;
        memcpy(&opts,(void *)(desc+8),4);
        opts|=1u<<16;
        memcpy((void *)(desc+8),&opts,4);
    }
    /* Match the original import reference counts for the linked image. */
    for (size_t i=0; i<sizeof descs/sizeof *descs; ++i) {
        uintptr_t desc=descs[i];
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
    struct boot_info info={head,0,0};
    setptr(KERNEL_BOOTINFO,(uintptr_t)&info);
    init(KERNEL_CODE,"Kernel");
    assert(*(uint64_t *)KERNEL_MODLIST==head);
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
#ifdef DARWINBOOTFILES_CODE
    init(FILES_CODE,"Files");
    init(DARWINBOOTFILES_CODE,"DarwinBootFiles");
    init(STDLOADER_CODE,"StdLoader");
    dynamic_test();
#endif
    return 0;
}
