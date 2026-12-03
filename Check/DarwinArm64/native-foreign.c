#define _GNU_SOURCE
#include "native-foreign-fixture.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>

int main(void)
{
    unsigned char variables[FOREIGN_VAR_BYTES] = {0};
    size_t size = sizeof foreign_code;
    unsigned char *code = mmap(0,size,PROT_READ|PROT_WRITE,
                               MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    assert(code != MAP_FAILED);
    memcpy(code,foreign_code,size);
    double (*sqrt_fn)(double) = sqrt;
    double (*frexp_fn)(double,int *) = frexp;
#define FIX(offset, target) do { uint64_t address=(uintptr_t)(target); memcpy(code+(offset),&address,8); } while(0)
#include "native-foreign-fixture.h"
#undef FIX
    __builtin___clear_cache((char *)code,(char *)code+size);
    assert(mprotect(code,size,PROT_READ|PROT_EXEC)==0);
    int (*entry)(void)=(int (*)(void))(uintptr_t)(code+FOREIGN_ENTRY);
    assert(entry()==37);
    assert(munmap(code,size)==0);
    return 0;
}
