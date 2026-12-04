#include "kernel.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#define ADR(a) ((long long)(uintptr_t)(a))
#define COUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))
#define LOAD(a) bbcp_kernel_load_library(ADR(a), COUNT(a))
#define SYMBOL(a,b) bbcp_kernel_library_symbol(ADR(a),COUNT(a),ADR(b),COUNT(b))

int main(void)
{
    static const uint16_t lib[] = {'l','i','b','m',0};
    static const uint16_t sqrt_name[] = {'s','q','r','t',0};
    static const uint16_t frexp_name[] = {'f','r','e','x','p',0};
    static const uint16_t missing[] = {'b','b','c','p','_','n','o','_','s','y','m',0};
    static const uint16_t invalid[] = {0x100,0};
    static const uint16_t unterminated[] = {'l','i','b','m'};
    assert(!SYMBOL(lib,sqrt_name));
    assert(!LOAD(missing));
    assert(!LOAD(invalid));
    assert(!LOAD(unterminated));
    assert(!bbcp_kernel_load_library(0, 0));
    assert(LOAD(lib));
    long long root = SYMBOL(lib,sqrt_name);
    assert(root);
    assert(LOAD(lib));
    assert(root == SYMBOL(lib,sqrt_name));
    assert(!SYMBOL(lib,missing));
    assert(!SYMBOL(missing,sqrt_name));
    assert(!SYMBOL(lib,unterminated));
    double (*sqrt_fn)(double) = (double (*)(double))(uintptr_t)root;
    double (*frexp_fn)(double,int *) =
        (double (*)(double,int *))(uintptr_t)SYMBOL(lib,frexp_name);
    assert(frexp_fn);
    int exponent = 0;
    assert(sqrt_fn(81.0) == 9.0);
    assert(frexp_fn(8.0,&exponent) == 0.5 && exponent == 4);
    puts("Native resolver: dlopen/dlsym, aliases, stable entries and missing/invalid names OK");
    return 0;
}
