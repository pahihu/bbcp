/* Test only: map a signed Mach-O's independently decoded dyld streams
 * and pass a real C argument vector to LC_MAIN. Darwin uses dyld instead. */
#include "bootimage.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "fixups.h"

int main(int argc, char **argv)
{
    assert(argc>=3);
    int slide=atoi(argv[2]);
    assert(slide==0 || slide==1);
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
    fprintf(stderr,"LC_MAIN mapping %p\n",(void*)addresses[slide]);
    free(data);
    /* Replace the mapper's arguments by bbcp's argv, including argv[0]. */
    argv[2]="bbcp-command.macho";
    return ((int (*)(int,char **))(addresses[slide]+ENTRY))(argc-2,argv+2);
}
