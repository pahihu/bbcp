#include "kernel.h"

#include <assert.h>
#include <stdint.h>
#include <string.h>

static void put32(unsigned char *dst, uint32_t x) { memcpy(dst, &x, 4); }
static void put64(unsigned char *dst, uint64_t x) { memcpy(dst, &x, 8); }
static long long addr(const void *p) { return (long long)(uintptr_t)p; }
#define CODE(f) ((long long)(uintptr_t)(f))

static void param(unsigned char *sig, unsigned i, int mode, long long type)
{
    put32(sig + 12 + i * 12, (uint32_t)mode);
    put64(sig + 16 + i * 12, (uint64_t)type);
}

struct Array { void *data; long long length; };
static long long aggregate(int *ref, const int *rec, const void *tag, struct Array arr)
{
    assert(tag == rec);
    *ref += *rec;
    return *ref + arr.length + ((int *)arr.data)[1];
}

static volatile long long wanted;
static int seen, reports;
static void visit(long long root) { if (root == wanted) ++seen; }
static void report(void)
{
    long long pc, sp, fp, value;
    int error, recursive;
    assert(bbcp_kernel_trap_info(&pc, &sp, &fp, &error, &value, &recursive));
    assert(pc && sp && fp && error == 135 && value == 9 && !recursive);
    ++reports;
}

static void raises(long long a, long long b, long long c)
{
    assert(a == 1 && b == 2 && c == 3);
    bbcp_kernel_raise(135, 9);
}
static void succeeds(long long a, long long b, long long c)
{
    assert(a + b + c == 6);
}
static void nested(long long a, long long b, long long c)
{
    assert(!bbcp_kernel_try(raises, a, b, c, report));
    assert(bbcp_kernel_try(succeeds, a, b, c, report));
}

int main(void)
{
    unsigned char sig[48] = {0}, record[24] = {0}, array[24] = {0};
    put32(record, 4); put32(record + 16, 1);
    put32(array + 16, 2 + 16);
    put64(sig, 10); put32(sig + 8, 3);
    param(sig, 0, 13, 6);
    param(sig, 1, 11, addr(record));
    param(sig, 2, 11, addr(array));
    int ref = 10, rec = 20, elements[] = {3, 4};
    long long par[] = {addr(&ref), addr(&rec), addr(&rec), addr(elements), 2};
    long long result = -1;
    assert(bbcp_kernel_call_signature(CODE(aggregate), addr(sig), sizeof sig,
                                      addr(par), 5, &result));
    assert(ref == 30 && result == 36);
    assert(!bbcp_kernel_call_signature(CODE(aggregate), addr(sig), sizeof sig - 1,
                                       addr(par), 5, &result));
    assert(!bbcp_kernel_call_signature(CODE(aggregate), addr(sig), sizeof sig,
                                       addr(par), 4, &result));
    param(sig, 2, 10, addr(array));
    assert(!bbcp_kernel_call_signature(CODE(aggregate), addr(sig), sizeof sig,
                                       addr(par), 5, &result));
    wanted = 0x123456789abcdefLL;
#if defined(__aarch64__)
    register long long root __asm__("x19") = wanted;
#elif defined(__x86_64__)
    register long long root __asm__("r12") = wanted;
#endif
    __asm__ volatile("" : "+r"(root));
    assert(bbcp_kernel_scan_roots(visit));
    __asm__ volatile("" : "+r"(root));
    assert(seen && root == wanted);
    assert(bbcp_kernel_try(nested, 1, 2, 3, report));
    assert(reports == 1);
    long long pc, sp, fp, value; int error, recursive;
    assert(!bbcp_kernel_trap_info(&pc, &sp, &fp, &error, &value, &recursive));
    return 0;
}
