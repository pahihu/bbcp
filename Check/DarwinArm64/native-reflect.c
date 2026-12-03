#define _GNU_SOURCE
#include "kernel.h"
#include "native-reflect-fixture.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>

static long long addr(const void *p) { return (long long)(uintptr_t)p; }
static void put64(unsigned char *dst, uint64_t x) { memcpy(dst,&x,8); }

int main(void)
{
    size_t size=sizeof reflect_code;
    void *code=mmap(0,size,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    assert(code!=MAP_FAILED);
    memcpy(code,reflect_code,size);
    __builtin___clear_cache(code,(char *)code+size);
    assert(mprotect(code,size,PROT_READ|PROT_EXEC)==0);
    put64(reflect_outer+24,addr(reflect_inner));
    put64(reflect_signature+16,addr(reflect_outer));
    int matrix[]={0,0,0,10,20,7};
    long long par[]={addr(matrix),3,2}, result=-1;
    assert(bbcp_kernel_call_signature_cp(addr((char *)code+REFLECT_ENTRY),
        addr(reflect_signature),sizeof reflect_signature,addr(par),3,&result));
    assert(result==37);
    assert(munmap(code,size)==0);
    return 0;
}
