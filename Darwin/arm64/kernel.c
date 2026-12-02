#if defined(__linux__)
#define _GNU_SOURCE
#endif
#include "kernel.h"

#include <fenv.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>

#ifdef __APPLE__
#include <ffi/ffi.h>
#else
#include <ffi.h>
#endif

int bbcp_kernel_fpu(void)
{
    return fesetenv(FE_DFL_ENV) == 0;
}

int bbcp_kernel_stack(long long *low, long long *high)
{
    uintptr_t base;
    size_t size;
#ifdef __APPLE__
    pthread_t thread = pthread_self();
    size = pthread_get_stacksize_np(thread);
    uintptr_t top = (uintptr_t)pthread_get_stackaddr_np(thread);
    if (!top || size > top) {
        return 0;
    }
    base = top - size;
#else
    pthread_attr_t attr;
    if (pthread_getattr_np(pthread_self(), &attr) != 0) {
        return 0;
    }
    void *start;
    int status = pthread_attr_getstack(&attr, &start, &size);
    pthread_attr_destroy(&attr);
    if (status != 0) {
        return 0;
    }
    base = (uintptr_t)start;
#endif
    if (!size || base > INT64_MAX || size > INT64_MAX - base) {
        return 0;
    }
    *low = (long long)base;
    *high = (long long)(base + size);
    return 1;
}

typedef union {
    int8_t i8;
    uint8_t u8;
    int16_t i16;
    uint16_t u16;
    int32_t i32;
    uint32_t u32;
    int64_t i64;
    void *pointer;
    float f32;
    double f64;
    ffi_arg word;
    ffi_sarg signed_word;
} CallValue;

static ffi_type *const scalar_types[] = {
    &ffi_type_void, &ffi_type_sint8, &ffi_type_uint8, &ffi_type_sint16,
    &ffi_type_uint16, &ffi_type_sint32, &ffi_type_uint32, &ffi_type_sint64,
    &ffi_type_pointer, &ffi_type_float, &ffi_type_double
};

static void decode(CallValue *value, int kind, long long bits)
{
    switch (kind) {
    case BB_CALL_I8: value->i8 = (int8_t)bits; break;
    case BB_CALL_U8: value->u8 = (uint8_t)bits; break;
    case BB_CALL_I16: value->i16 = (int16_t)bits; break;
    case BB_CALL_U16: value->u16 = (uint16_t)bits; break;
    case BB_CALL_I32: value->i32 = (int32_t)bits; break;
    case BB_CALL_U32: value->u32 = (uint32_t)bits; break;
    case BB_CALL_I64: value->i64 = (int64_t)bits; break;
    case BB_CALL_POINTER: value->pointer = (void *)(uintptr_t)bits; break;
    case BB_CALL_FLOAT: {
        uint32_t short_bits = (uint32_t)bits;
        memcpy(&value->f32, &short_bits, sizeof short_bits);
        break;
    }
    case BB_CALL_DOUBLE: memcpy(&value->f64, &bits, sizeof bits); break;
    }
}

static long long encode(const CallValue *value, int kind)
{
    switch (kind) {
    case BB_CALL_VOID: return 0;
    case BB_CALL_I8: return (int8_t)value->signed_word;
    case BB_CALL_U8: return (uint8_t)value->word;
    case BB_CALL_I16: return (int16_t)value->signed_word;
    case BB_CALL_U16: return (uint16_t)value->word;
    case BB_CALL_I32: return (int32_t)value->signed_word;
    case BB_CALL_U32: return (uint32_t)value->word;
    case BB_CALL_I64: return value->i64;
    case BB_CALL_POINTER: return (long long)(intptr_t)value->pointer;
    case BB_CALL_FLOAT: {
        uint32_t bits;
        memcpy(&bits, &value->f32, sizeof bits);
        return bits;
    }
    case BB_CALL_DOUBLE: {
        long long bits;
        memcpy(&bits, &value->f64, sizeof bits);
        return bits;
    }
    }
    return 0;
}

int bbcp_kernel_call(long long target, int result_kind, long long kinds,
                     long long values, int count, long long *result)
{
    enum { max_args = 32 };
    if (!target || !result || result_kind < BB_CALL_VOID || result_kind > BB_CALL_DOUBLE ||
        count < 0 || count > max_args || (count && (!kinds || !values))) {
        return 0;
    }
    const int *kind = (const int *)(uintptr_t)kinds;
    const long long *bits = (const long long *)(uintptr_t)values;
    ffi_type *types[max_args];
    void *arguments[max_args];
    CallValue data[max_args];
    for (int i = 0; i < count; ++i) {
        if (kind[i] <= BB_CALL_VOID || kind[i] > BB_CALL_DOUBLE) {
            return 0;
        }
        types[i] = scalar_types[kind[i]];
        decode(&data[i], kind[i], bits[i]);
        arguments[i] = &data[i];
    }
    ffi_cif signature;
    if (ffi_prep_cif(&signature, FFI_DEFAULT_ABI, (unsigned)count,
                     scalar_types[result_kind], types) != FFI_OK) {
        return 0;
    }
    CallValue returned = {0};
    ffi_call(&signature, (void (*)(void))(uintptr_t)target, &returned, arguments);
    *result = encode(&returned, result_kind);
    return 1;
}

/* The packed reflection data deliberately has no C struct overlay: some
 * 64-bit descriptors are only four-byte aligned in the existing OCF format. */
static uint64_t read64(const unsigned char *p)
{
    uint64_t x;
    memcpy(&x, p, sizeof x);
    return x;
}

static uint32_t read32(const unsigned char *p)
{
    uint32_t x;
    memcpy(&x, p, sizeof x);
    return x;
}

static int signature_kind(uint64_t type, int result)
{
    switch (type) {
    case 0: return result ? BB_CALL_VOID : -1; /* BYTE also encodes as 0 */
    case 1: case 2: return BB_CALL_U8;
    case 3: return BB_CALL_U16;
    case 4: return BB_CALL_I8;
    case 5: return BB_CALL_I16;
    case 6: case 34: return BB_CALL_I32;
    case 7: return BB_CALL_FLOAT;
    case 8: return BB_CALL_DOUBLE;
    case 9: return BB_CALL_U32;
    case 10: return BB_CALL_I64;
    case 12: case 13: return BB_CALL_POINTER;
    default:
        if (type >= 256) {
            unsigned form = read32((const unsigned char *)(uintptr_t)type + 16) & 3;
            if (form == 0 || form == 3) return BB_CALL_POINTER;
        }
        return -1;
    }
}

int bbcp_kernel_call_signature(long long target, long long signature,
                              int signature_bytes, long long values,
                              int count, long long *result)
{
    enum { max_args = 32 };
    if (!target || !signature || !result || signature_bytes < 12 ||
        count < 0 || count > max_args || (count && !values)) return 0;
    const unsigned char *sig = (const unsigned char *)(uintptr_t)signature;
    const long long *bits = (const long long *)(uintptr_t)values;
    uint32_t parameters = read32(sig + 8);
    if (parameters > max_args || parameters > (unsigned)(signature_bytes - 12) / 12)
        return 0;
    int ret = signature_kind(read64(sig), 1);
    if (ret < 0) return 0;

    /* Native C backend passes record values indirectly and copies them in
     * the callee. References carry (address, native dynamic type tag).
     * Fixed arrays and ANYREC are not yet supported by that backend. */
    struct ArrayValue { void *data; long long length; } arrays[max_args];
    ffi_type *array_fields[] = { &ffi_type_pointer, &ffi_type_sint64, NULL };
    ffi_type array_type = { 0, 0, FFI_TYPE_STRUCT, array_fields };
    ffi_type *types[max_args];
    void *arguments[max_args];
    CallValue data[max_args];
    int in = 0, out = 0;
    for (uint32_t i = 0; i < parameters; ++i) {
        const unsigned char *p = sig + 12 + 12 * i;
        unsigned mode = read32(p) & 15;
        uint64_t type = read64(p + 4);
        if (mode < 10 || mode > 13 || in >= count) return 0;
        int kind = signature_kind(type, 0);
        if (kind >= 0) {
            if (mode != 10) kind = BB_CALL_POINTER;
            types[out] = scalar_types[kind];
            decode(&data[out], kind, bits[in++]);
            arguments[out] = &data[out];
            ++out;
        } else if (type >= 256) {
            const unsigned char *desc = (const unsigned char *)(uintptr_t)type;
            uint32_t id = read32(desc + 16);
            unsigned form = id & 3;
            if (in + 2 > count || !bits[in]) return 0;
            if (form == 1) {
                types[out] = &ffi_type_pointer;
                decode(&data[out], BB_CALL_POINTER, bits[in++]);
                arguments[out] = &data[out];
                ++out;
                if (mode != 10) {
                    if (!bits[in]) return 0;
                    types[out] = &ffi_type_pointer;
                    decode(&data[out], BB_CALL_POINTER, bits[in]);
                    arguments[out] = &data[out];
                    ++out;
                }
                ++in;
            } else if (form == 2 && !read32(desc) &&
                       ((id >> 4) & 15) == 1 && mode != 10) {
                if (bits[in + 1] < 0) return 0;
                arrays[out].data = (void *)(uintptr_t)bits[in++];
                arrays[out].length = bits[in++];
                types[out] = &array_type;
                arguments[out] = &arrays[out];
                ++out;
            } else return 0;
        } else return 0;
    }
    if (in != count) return 0;
    ffi_cif cif;
    if (ffi_prep_cif(&cif, FFI_DEFAULT_ABI, (unsigned)out,
                     scalar_types[ret], types) != FFI_OK) return 0;
    CallValue returned = {0};
    ffi_call(&cif, (void (*)(void))(uintptr_t)target, &returned, arguments);
    *result = encode(&returned, ret);
    return 1;
}

int bbcp_kernel_scan_roots(BbRootVisitor visit)
{
    long long low, high;
    if (!visit || !bbcp_kernel_stack(&low, &high)) return 0;
    /* A call boundary spills caller-saved live values in its caller. Save
     * the nonvolatile GPRs explicitly (setjmp may encode pointers). */
    uintptr_t regs[12] = {0};
    uintptr_t sp;
#if defined(__aarch64__)
    __asm__ volatile(
        "stp x19, x20, [%0, #0]\n\t"
        "stp x21, x22, [%0, #16]\n\t"
        "stp x23, x24, [%0, #32]\n\t"
        "stp x25, x26, [%0, #48]\n\t"
        "stp x27, x28, [%0, #64]\n\t"
        "stp x29, x30, [%0, #80]" : : "r"(regs) : "memory");
    __asm__ volatile("mov %0, sp" : "=r"(sp));
#elif defined(__x86_64__)
    __asm__ volatile(
        "mov %%rbx, 0(%0)\n\t"
        "mov %%rbp, 8(%0)\n\t"
        "mov %%r12, 16(%0)\n\t"
        "mov %%r13, 24(%0)\n\t"
        "mov %%r14, 32(%0)\n\t"
        "mov %%r15, 40(%0)" : : "r"(regs) : "memory");
    __asm__ volatile("mov %%rsp, %0" : "=r"(sp));
#else
    return 0;
#endif
    if (sp < (uintptr_t)low || sp >= (uintptr_t)high) return 0;
    for (unsigned i = 0; i < sizeof regs / sizeof regs[0]; ++i)
        visit((long long)regs[i]);
    /* Match Kernel.MarkLocals: scan overlapping address words at 4-byte
     * increments, without reading beyond the stack's upper boundary. */
    for (uintptr_t p = (sp + 3) & ~(uintptr_t)3;
         p <= (uintptr_t)high - sizeof(uintptr_t); p += 4) {
        uintptr_t candidate;
        memcpy(&candidate, (const void *)p, sizeof candidate);
        visit((long long)candidate);
    }
    return 1;
}

/* Keep this state in one shared runtime image, never in each module. */
#include <setjmp.h>
#include <stdlib.h>

typedef struct TrapScope {
    jmp_buf env;
    struct TrapScope *outer;
} TrapScope;

typedef struct {
    long long pc, sp, fp, value;
    int error, recursive;
} TrapInfo;

static _Thread_local TrapScope *active_scope;
static _Thread_local TrapInfo active_trap;
static _Thread_local BbTrapHandler active_handler;

int bbcp_kernel_try(BbTryHandler body, long long a, long long b, long long c,
                    BbTrapHandler handler)
{
    if (!body) return 0;
    TrapScope scope;
    scope.outer = active_scope;
    BbTrapHandler previous_handler = active_handler;
    active_handler = handler;
    TrapInfo previous = active_trap;
    active_scope = &scope;
    int raised = setjmp(scope.env);
    if (!raised) body(a, b, c);
    active_scope = scope.outer;
    active_trap = previous;
    active_handler = previous_handler;
    return !raised;
}

int bbcp_kernel_try_address(long long body, long long a, long long b, long long c,
                            long long handler)
{
    return bbcp_kernel_try((BbTryHandler)(uintptr_t)body, a, b, c,
                          (BbTrapHandler)(uintptr_t)handler);
}

int bbcp_kernel_trap_info(long long *pc, long long *sp, long long *fp,
                          int *error, long long *value, int *recursive)
{
    if (!pc || !sp || !fp || !error || !value || !recursive) return 0;
    *pc = active_trap.pc;
    *sp = active_trap.sp;
    *fp = active_trap.fp;
    *error = active_trap.error;
    *value = active_trap.value;
    *recursive = active_trap.recursive;
    return *pc != 0;
}

_Noreturn void bbcp_kernel_raise(int error, long long value)
{
    TrapScope *scope = active_scope;
    if (!scope) abort();
    active_trap.recursive = active_trap.pc != 0;
    active_trap.pc = (long long)(uintptr_t)__builtin_extract_return_addr(
        __builtin_return_address(0));
    uintptr_t caller_fp;
    memcpy(&caller_fp, __builtin_frame_address(0), sizeof caller_fp);
    active_trap.fp = (long long)caller_fp;
    uintptr_t sp;
#if defined(__aarch64__)
    __asm__ volatile("mov %0, sp" : "=r"(sp));
#elif defined(__x86_64__)
    __asm__ volatile("mov %%rsp, %0" : "=r"(sp));
#else
    sp = (uintptr_t)&scope;
#endif
    active_trap.sp = (long long)sp;
    active_trap.error = error;
    active_trap.value = value;
    /* Handler runs before the stack is unwound. A trap during reporting
     * without its own Try must not reenter the same handler indefinitely. */
    BbTrapHandler report = active_handler;
    active_handler = NULL;
    if (report) report();
    longjmp(scope->env, 1);
}
