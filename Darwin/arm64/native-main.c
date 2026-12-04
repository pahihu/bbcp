/* Native bootstrap executable. All CP instructions come from processor-13
 * OCF, not from the temporary CP-to-C backend. */
#define _DARWIN_C_SOURCE
#include "bootimage.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static uintptr_t image_base;
#include "image.h"

struct boot_info { uint64_t mod_list, argv; int32_t argc; };
_Static_assert(offsetof(struct boot_info, argc)==16, "Kernel.BootInfo ABI");

static void putptr(uintptr_t address, uintptr_t value)
{
    memcpy((void *)address,&value,sizeof value);
}

int main(int argc,char **argv)
{
    if (argc!=3) {
        fprintf(stderr,"Usage: %s OCF-root ModuleName\n",argv[0]);
        return 2;
    }
    /* Component Pascal identifiers are ASCII in this initial CLI. */
    uint16_t name[256];
    size_t len=strlen(argv[2]);
    if (!len || len>=sizeof name/sizeof *name) return 2;
    for (size_t i=0;i<len;++i) {
        unsigned char c=(unsigned char)argv[2][i];
        if (!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||
              (i>0&&c>='0'&&c<='9'))) return 2;
        name[i]=c;
    }
    name[len]=0;
    if (chdir(argv[1])) { perror(argv[1]); return 2; }
    image_base=bbcp_boot_image(IMAGE_SIZE,segments,sizeof segments/sizeof *segments,
        internal_fixes,sizeof internal_fixes/sizeof *internal_fixes,
        foreign_fixes,sizeof foreign_fixes/sizeof *foreign_fixes);
    if (!image_base) { fprintf(stderr,"Cannot map native bootstrap image\n"); return 1; }
    uintptr_t head=0;
    for (size_t i=0;i<sizeof boot_modules/sizeof *boot_modules;++i) {
        uintptr_t desc=image_base+boot_modules[i].desc;
        putptr(desc,head);
        head=desc;
        /* Linked module, initialized explicitly in dependency order. */
        uint32_t opts;
        memcpy(&opts,(void *)(desc+8),4);
        opts|=1u<<16;
        memcpy((void *)(desc+8),&opts,4);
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
    putptr(KERNEL_BOOTINFO,(uintptr_t)&info);
    for (size_t i=0;i<sizeof boot_modules/sizeof *boot_modules;++i)
        ((void (*)(void))(image_base+boot_modules[i].code))();
    uintptr_t mod=((uintptr_t (*)(const uint16_t *,int))KERNEL_THISMOD)(name,(int)len+1);
    if (!mod) { fprintf(stderr,"Cannot load %s\n",argv[2]); return 1; }
    printf("Initialized %s\n",argv[2]);
    return 0;
}
