/* Linux/AArch64 execution witness for the actual emitted Mach-O code.
 * dyld is not present: the independently decoded streams are applied
 * by the existing bootstrap mapper before entering LC_MAIN. */
#include "bootimage.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "fixups.h"

int main(int argc, char **argv)
{
    assert(argc==2);
    FILE *f=fopen(argv[1],"rb");
    assert(f);
    unsigned char *data=malloc(IMAGE_SIZE);
    assert(data && fread(data,1,IMAGE_SIZE,f)==IMAGE_SIZE);
    fclose(f);
    struct segment seg[]={{0,TEXT_SIZE,data,1},
                          {TEXT_SIZE,IMAGE_SIZE-TEXT_SIZE,data+TEXT_SIZE,0}};
    uintptr_t addresses[2];
    for(int i=0;i<2;i++) {
        addresses[i]=bbcp_boot_image(IMAGE_SIZE,seg,2,internal,
            sizeof internal/sizeof *internal,foreign,sizeof foreign/sizeof *foreign);
        assert(addresses[i]);
    }
    assert(addresses[0]!=addresses[1]);
    for(int i=0;i<2;i++) {
        int result=((int (*)(void))(addresses[i]+ENTRY))();
        assert(result==0);
        printf("Linked Mach-O entry returned %d at independent mapping %p\n",result,(void*)addresses[i]);
    }
    free(data);
    return 0;
}
