#if defined(__linux__)
#define _GNU_SOURCE
#elif defined(__APPLE__)
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#define _DARWIN_C_SOURCE
#endif
#include "kernel.h"

#include <fenv.h>
#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#if defined(__arm64e__)
#include <ptrauth.h>
#endif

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
/* Native direct CP backend uses flattened arguments. Keep the bootstrap
 * C aggregate convention above separate. Original packed Signature is
 * unchanged, including address + tag/size and inner-first length words. */
static size_t cp_element_size(uint64_t type, unsigned depth)
{
    if (depth > 16) return 0;
    int kind = signature_kind(type, 0);
    switch (kind) {
    case BB_CALL_I8: case BB_CALL_U8: return 1;
    case BB_CALL_I16: case BB_CALL_U16: return 2;
    case BB_CALL_I32: case BB_CALL_U32: case BB_CALL_FLOAT: return 4;
    case BB_CALL_I64: case BB_CALL_POINTER: case BB_CALL_DOUBLE: return 8;
    default: break;
    }
    if (type < 256) return 0; /* ambiguous BYTE/untagged descriptor */
    const unsigned char *d = (const unsigned char *)(uintptr_t)type;
    uint32_t size = read32(d), form = read32(d+16) & 3;
    if (form == 1) return size;
    if (form == 2 && size) {
        size_t element = cp_element_size(read64(d+24), depth+1);
        if (element && size <= SIZE_MAX/element) return size*element;
    }
    return 0;
}

int bbcp_kernel_call_signature_cp(long long target, long long signature,
                                 int signature_bytes, long long values,
                                 int count, long long *result)
{
    enum { max_args = 32, max_copy = 30000 };
    if (!target || !signature || !result || signature_bytes < 12 ||
        count < 0 || count > max_args || (count && !values)) return 0;
    const unsigned char *sig = (const unsigned char *)(uintptr_t)signature;
    const long long *bits = (const long long *)(uintptr_t)values;
    uint32_t parameters = read32(sig+8);
    if (parameters > max_args || parameters > (unsigned)(signature_bytes-12)/12)
        return 0;
    int ret = signature_kind(read64(sig), 1);
    if (ret < 0) return 0;
    int kinds[max_args], in = 0, out = 0;
    long long flat[max_args];
    /* Stack copies remain visible to the original conservative collector. */
    _Alignas(16) unsigned char copies[max_copy] = {0};
    size_t used = 0;
#define APPEND(k,v) do { if (out >= max_args) return 0; kinds[out]=(k); flat[out++]=(v); } while (0)
    for (uint32_t i = 0; i < parameters; ++i) {
        const unsigned char *p = sig+12+12*i;
        unsigned mode = read32(p) & 15;
        uint64_t type = read64(p+4);
        if (mode < 10 || mode > 13 || in >= count) return 0;
        int kind = signature_kind(type, 0);
        if (kind >= 0) {
            APPEND(mode == 10 ? kind : BB_CALL_POINTER,bits[in++]);
        } else if (type == 11) { /* ANYREC: explicit address and descriptor */
            if (mode == 10 || in+2 > count || !bits[in] || !bits[in+1]) return 0;
            APPEND(BB_CALL_POINTER,bits[in++]);
            APPEND(BB_CALL_POINTER,bits[in++]);
        } else if (type >= 256) {
            const unsigned char *d = (const unsigned char *)(uintptr_t)type;
            uint32_t size = read32(d), id = read32(d+16), form = id & 3;
            if (in+2 > count || !bits[in]) return 0;
            long long address = bits[in++];
            if (form == 1) {
                if (!bits[in]) return 0;
                APPEND(BB_CALL_POINTER,address);
                if (mode != 10) APPEND(BB_CALL_POINTER,bits[in]);
                ++in; /* value record is copied by the generated callee */
            } else if (form == 2 && size) {
                size_t bytes = cp_element_size(type,0);
                if (!bytes || bits[in] < 0 || (uint64_t)bits[in] != bytes) return 0;
                ++in;
                APPEND(BB_CALL_POINTER,address); /* value copied by callee */
            } else if (form == 2) {
                unsigned rank = (id >> 4) & 15;
                if (!rank || rank > (unsigned)(count-in)) return 0;
                uint64_t leaf = type;
                for (unsigned k=0; k<rank; ++k) {
                    if (leaf < 256) return 0;
                    const unsigned char *a = (const unsigned char *)(uintptr_t)leaf;
                    if (read32(a) || (read32(a+16)&3)!=2) return 0;
                    leaf=read64(a+24);
                }
                size_t bytes=cp_element_size(leaf,0);
                if (!bytes) return 0;
                for (unsigned k=0; k<rank; ++k) {
                    long long len=bits[in+k];
                    if (len<0 || len>INT32_MAX || (len && bytes>SIZE_MAX/(size_t)len)) return 0;
                    bytes *= (size_t)len;
                }
                if (mode == 10) {
                    used=(used+15)&~(size_t)15;
                    if (used > max_copy || bytes > max_copy-used) return 0;
                    if (bytes) memcpy(copies+used,(const void *)(uintptr_t)address,bytes);
                    address=(long long)(uintptr_t)(copies+used);
                    used+=bytes;
                }
                APPEND(BB_CALL_POINTER,address);
                for (unsigned k=0; k<rank; ++k) APPEND(BB_CALL_I32,bits[in++]);
            } else return 0;
        } else return 0;
    }
#undef APPEND
    if (in != count) return 0;
    return bbcp_kernel_call(target,ret,(long long)(uintptr_t)kinds,
                            (long long)(uintptr_t)flat,out,result);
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

int bbcp_kernel_scan_roots_address(long long visit)
{
    return bbcp_kernel_scan_roots((BbRootVisitor)(uintptr_t)visit);
}


/* Keep this state in one shared runtime image, never in each module. */
#include <setjmp.h>
#include <stdlib.h>
#include <signal.h>
#include <stdatomic.h>
#include <ucontext.h>

/* The original loader installs executable code on the CP thread. Publish
 * immutable ranges before returning to CP; unlink before freeing nodes.
 * The signal handler only reads lock-free pointers, never allocates.
 * Partial invalidation conservatively drops the entire overlapping range. */
typedef struct CodeRange {
    uintptr_t low, high;
    _Atomic(struct CodeRange *) next;
} CodeRange;
static _Thread_local _Atomic(CodeRange *) code_ranges;

void bbcp_kernel_unregister_code(long long low, long long high)
{
    if (low <= 0 || high <= low) return;
    _Atomic(CodeRange *) *link = &code_ranges;
    CodeRange *p;
    while ((p = atomic_load_explicit(link, memory_order_acquire))) {
        if ((uintptr_t)low < p->high && (uintptr_t)high > p->low) {
            atomic_store_explicit(link, atomic_load(&p->next), memory_order_release);
            free(p);
        } else link = &p->next;
    }
}

int bbcp_kernel_register_code(long long low, long long high)
{
    if (low <= 0 || high <= low || (low & 3) || (high & 3)) return 0;
    CodeRange *p = malloc(sizeof *p);
    if (!p) return 0;
    p->low = (uintptr_t)low; p->high = (uintptr_t)high;
    atomic_init(&p->next, NULL);
    if (!atomic_is_lock_free(&p->next) || !atomic_is_lock_free(&code_ranges)) {
        free(p); return 0;
    }
    bbcp_kernel_unregister_code(low, high);
    atomic_store(&p->next, atomic_load(&code_ranges));
    atomic_store_explicit(&code_ranges, p, memory_order_release);
    return 1;
}

enum {
    NATIVE_TRACE_LIMIT = 64,
    NATIVE_FRAME_BYTES = 1024,
    NATIVE_TRACE_BYTES = 8192
};

typedef struct {
    _Atomic uintptr_t pc, fp;
    volatile sig_atomic_t start, length;
} NativeFrame;

typedef struct {
    NativeFrame frames[NATIVE_TRACE_LIMIT];
    _Atomic unsigned char *values;
    volatile sig_atomic_t count, truncated;
} NativeTrace;

typedef struct TrapScope {
    sigjmp_buf env;
    struct TrapScope *outer;
    uintptr_t code_low, code_high;
    int loaded_code;
    uintptr_t stack_low, stack_high;
    NativeTrace *trace;
} TrapScope;

typedef struct {
    long long pc, sp, fp, value;
    int error, recursive;
} TrapInfo;

static _Thread_local _Atomic(TrapScope *) active_scope;
static _Thread_local TrapInfo active_trap;
static _Thread_local BbTrapHandler active_handler;

/* Hardware recovery is opt-in for a bounded, mapped generated-code range.
 * Only the thread's innermost native scope can recover. Never execute
 * Kernel callbacks or allocate memory from a signal handler. */
static _Thread_local volatile sig_atomic_t native_pending, native_error;
static _Thread_local _Atomic uintptr_t native_pc, native_sp, native_fp, native_value;
static _Thread_local TrapInfo native_context;
static _Thread_local NativeTrace *active_trace;
#if defined(__aarch64__) || defined(__arm64__)
static const int fault_signals[] = {SIGTRAP, SIGSEGV, SIGBUS, SIGILL, SIGFPE};
static struct sigaction prior_actions[sizeof fault_signals / sizeof fault_signals[0]];
static pthread_mutex_t native_lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned native_users;

static void forward_fault(int sig, siginfo_t *info, void *context)
{
    for (size_t i = 0; i < sizeof fault_signals / sizeof fault_signals[0]; ++i) {
        if (fault_signals[i] != sig) continue;
        const struct sigaction *old = &prior_actions[i];
        if (old->sa_handler == SIG_IGN) return;
        if (old->sa_handler == SIG_DFL) {
            if (sigaction(sig, old, NULL) != 0) _Exit(128 + sig);
            raise(sig);
            return;
        }
        if (old->sa_flags & SA_SIGINFO) old->sa_sigaction(sig, info, context);
        else old->sa_handler(sig);
        return;
    }
    _Exit(128 + sig);
}

static uintptr_t code_end(const TrapScope *scope, uintptr_t pc)
{
    uintptr_t end = 0;
    if (scope && scope->code_low) {
        if (pc >= scope->code_low && pc < scope->code_high) end = scope->code_high;
        if (!end && scope->loaded_code) {
            for (CodeRange *p = atomic_load_explicit(&code_ranges, memory_order_acquire);
                 p; p = atomic_load_explicit(&p->next, memory_order_acquire)) {
                if (pc >= p->low && pc < p->high) { end = p->high; break; }
            }
        }
    }
    return end;
}

/* Snapshot frame records while they are live. Only the interrupted thread's
 * stack above SP and below the protected caller's frame is eligible. A bad
 * link ends the snapshot before anything can follow it. */
static void capture_trace(TrapScope *scope, uintptr_t pc, uintptr_t sp, uintptr_t fp)
{
    NativeTrace *trace = scope->trace;
    int count = 0, truncated = 0, used = 0;
    uintptr_t low = scope->stack_low, high = scope->stack_high;
    do {
        NativeFrame *frame = &trace->frames[count++];
        atomic_store_explicit(&frame->pc, pc, memory_order_relaxed);
        atomic_store_explicit(&frame->fp, fp, memory_order_relaxed);
        frame->length = 0;

        if (!fp || fp == high) break;
        if (sp < low || sp >= high || fp < sp || fp > high - 16 || (fp & 7)) {
            truncated = 1;
            break;
        }
        if (trace->values && used < NATIVE_TRACE_BYTES && code_end(scope, pc)) {
            uintptr_t length = fp - sp;
            if (length > NATIVE_FRAME_BYTES) length = NATIVE_FRAME_BYTES;
            if (length > (uintptr_t)(NATIVE_TRACE_BYTES - used))
                length = (uintptr_t)(NATIVE_TRACE_BYTES - used);
            const volatile unsigned char *bytes = (const volatile unsigned char *)(fp - length);
            frame->start = used;
            for (uintptr_t i = 0; i < length; ++i)
                atomic_store_explicit(&trace->values[used++], bytes[i], memory_order_relaxed);
            frame->length = (sig_atomic_t)length;
        }
        const volatile uintptr_t *record = (const volatile uintptr_t *)fp;
        uintptr_t caller = record[0];
        if (!caller || caller == high) break;
        if (caller <= fp || caller > high - 16 || (caller & 7) ||
            count == NATIVE_TRACE_LIMIT) {
            truncated = 1;
            break;
        }
        uintptr_t link = record[1];
#if defined(__arm64e__)
        link = (uintptr_t)ptrauth_strip((void *)link, ptrauth_key_return_address);
#endif
        if (link < 4 || (link & 3)) {
            truncated = 1;
            break;
        }
        pc = link - 4; /* The call instruction, not the following instruction. */
        sp = fp + 16;
        fp = caller;
    } while (1);
    trace->truncated = truncated;
    trace->count = count;
}

static void native_fault(int sig, siginfo_t *info, void *raw_context)
{
    TrapScope *scope = atomic_load_explicit(&active_scope, memory_order_relaxed);
    ucontext_t *uc = raw_context;
    uintptr_t pc, sp, fp;
#ifdef __APPLE__
#if defined(__arm64e__)
    pc = (uintptr_t)__darwin_arm_thread_state64_get_pc(uc->uc_mcontext->__ss);
    sp = (uintptr_t)__darwin_arm_thread_state64_get_sp(uc->uc_mcontext->__ss);
    fp = (uintptr_t)__darwin_arm_thread_state64_get_fp(uc->uc_mcontext->__ss);
#else
    pc = uc->uc_mcontext->__ss.__pc;
    sp = uc->uc_mcontext->__ss.__sp;
    fp = uc->uc_mcontext->__ss.__fp;
#endif
#else
    pc = uc->uc_mcontext.pc;
    sp = uc->uc_mcontext.sp;
    fp = uc->uc_mcontext.regs[29];
#endif
    uintptr_t end = code_end(scope, pc);
    int synchronous = info && info->si_code > 0;

    #ifdef __APPLE__
    if (sig == SIGTRAP && info) {
        uint32_t esr = uc->uc_mcontext->__es.__esr;
        synchronous = ((esr >> 26) == 0x3c);
    }
    #endif

    if (!end || !synchronous || native_pending) {
        forward_fault(sig, info, raw_context);
        return;
    }
    int number = sig == SIGSEGV || sig == SIGBUS ? 203 :
                 sig == SIGFPE ? 139 : 202;
    if (sig == SIGTRAP && end - pc >= 4 && !(pc & 3)) {
        /* The opt-in range is required to be readable executable code. */
        uint32_t instruction = *(const volatile uint32_t *)pc;
        if ((instruction & UINT32_C(0xffe0001f)) == UINT32_C(0xd4200000))
            number = (instruction >> 5) & 0xffff;
    }
    atomic_store_explicit(&native_pc, pc, memory_order_relaxed);
    atomic_store_explicit(&native_sp, sp, memory_order_relaxed);
    atomic_store_explicit(&native_fp, fp, memory_order_relaxed);
    atomic_store_explicit(&native_value, (uintptr_t)info->si_addr, memory_order_relaxed);
    native_error = number;
    capture_trace(scope, pc, sp, fp);
    native_pending = 1;
    siglongjmp(scope->env, 2);
}

static int acquire_fault_handlers(void)
{
    if (!atomic_is_lock_free(&active_scope) || !atomic_is_lock_free(&native_pc) ||
        !atomic_is_lock_free(&native_sp) || !atomic_is_lock_free(&native_fp) ||
        !atomic_is_lock_free(&native_value)) return 0;
    if (pthread_mutex_lock(&native_lock) != 0) return 0;
    if (native_users) {
        ++native_users;
        pthread_mutex_unlock(&native_lock);
        return 1;
    }
    /* Do not replace a debugger, runtime, or application signal handler.
     * An existing custom action requires an explicit platform adapter. */
    for (size_t j = 0; j < sizeof fault_signals / sizeof fault_signals[0]; ++j) {
        if (sigaction(fault_signals[j], NULL, &prior_actions[j]) != 0 ||
            prior_actions[j].sa_handler != SIG_DFL) {
            pthread_mutex_unlock(&native_lock);
            return 0;
        }
    }
    struct sigaction action;
    memset(&action, 0, sizeof action);
    sigemptyset(&action.sa_mask);
    for (size_t i = 0; i < sizeof fault_signals / sizeof fault_signals[0]; ++i)
        sigaddset(&action.sa_mask, fault_signals[i]);
    action.sa_sigaction = native_fault;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    size_t i = 0;
    for (; i < sizeof fault_signals / sizeof fault_signals[0]; ++i) {
        if (sigaction(fault_signals[i], &action, NULL) != 0) {
            while (i) {
                --i;
                sigaction(fault_signals[i], &prior_actions[i], NULL);
            }
            pthread_mutex_unlock(&native_lock);
            return 0;
        }
    }
    native_users = 1;
    pthread_mutex_unlock(&native_lock);
    return 1;
}

static void release_fault_handlers(void)
{
    if (pthread_mutex_lock(&native_lock) != 0) abort();
    if (!native_users) abort();
    if (!--native_users) {
        for (size_t i = 0; i < sizeof fault_signals / sizeof fault_signals[0]; ++i)
            if (sigaction(fault_signals[i], &prior_actions[i], NULL) != 0) abort();
    }
    pthread_mutex_unlock(&native_lock);
}
#endif

static int protected_call(BbTryHandler body, long long a, long long b, long long c,
                          BbTrapHandler handler, uintptr_t low, uintptr_t high, int loaded_code,
                          uintptr_t stack_low, uintptr_t stack_high, NativeTrace *trace)
{
    if (!body) return 0;
    TrapScope scope;
    scope.outer = atomic_load(&active_scope);
    scope.code_low = low;
    scope.code_high = high;
    scope.loaded_code = loaded_code;
    scope.stack_low = stack_low;
    uintptr_t boundary = (uintptr_t)__builtin_frame_address(0);
    scope.stack_high = boundary < stack_high ? boundary : stack_high;
    scope.trace = trace;
    BbTrapHandler previous_handler = active_handler;
    TrapInfo previous = active_trap, previous_native = native_context;
    /* Kernel invokes its trap viewer through another protected call.
     * Keep the snapshot paired with active_trap across that call. */
    NativeTrace *previous_trace = active_trace;
    active_handler = handler;
    memset(&native_context, 0, sizeof native_context);
    int raised = sigsetjmp(scope.env, 1);
    if (!raised) {
        atomic_store(&active_scope, &scope);
        body(a, b, c);
    } else if (raised == 2 && native_pending) {
        native_context.pc = (long long)atomic_load(&native_pc);
        native_context.sp = (long long)atomic_load(&native_sp);
        native_context.fp = (long long)atomic_load(&native_fp);
        native_context.error = native_error;
        native_context.value = (long long)atomic_load(&native_value);
        native_context.recursive = previous.pc != 0;
        native_pending = 0;
        active_trap = native_context;
        active_trace = trace;
        /* The original activation has unwound. Do not hand a stale frame
         * pointer or stack pointer to Kernel's live-frame walker. */
        active_trap.fp = 0;
        active_trap.sp = 0;
        BbTrapHandler report = active_handler;
        active_handler = NULL;
        if (report) report();
    }
    atomic_store(&active_scope, scope.outer);
    active_trap = previous;
    native_context = previous_native;
    active_trace = previous_trace;
    active_handler = previous_handler;
    return !raised;
}

int bbcp_kernel_try(BbTryHandler body, long long a, long long b, long long c,
                    BbTrapHandler handler)
{
    return protected_call(body, a, b, c, handler, 0, 0, 0, 0, 0, NULL);
}

static int try_native(BbTryHandler body, long long a, long long b, long long c,
                      BbTrapHandler handler, long long low, long long high, int loaded_code)
{
#if defined(__aarch64__) || defined(__arm64__)
    if (!body || low <= 0 || high <= low || (low & 3) || (high & 3)) return -1;
    long long stack_low, stack_high;
    if (!bbcp_kernel_stack(&stack_low, &stack_high)) return -1;
    NativeTrace trace;
    if (!atomic_is_lock_free(&trace.frames[0].pc)) return -1;
    stack_t prior, alt;
    void *memory = NULL;
    if (sigaltstack(NULL, &prior) != 0 || (prior.ss_flags & SS_ONSTACK)) return -1;
    if (prior.ss_flags & SS_DISABLE) {
        size_t size = SIGSTKSZ > 65536 ? (size_t)SIGSTKSZ : 65536;
        memory = malloc(size);
        if (!memory) return -1;
        alt.ss_sp = memory;
        alt.ss_size = size;
        alt.ss_flags = 0;
        if (sigaltstack(&alt, NULL) != 0) { free(memory); return -1; }
    } else if (prior.ss_size < (size_t)MINSIGSTKSZ) return -1;
    int result = -1;
    if (acquire_fault_handlers()) {
        trace.values = NULL;
        if (ATOMIC_CHAR_LOCK_FREE == 2)
            trace.values = malloc(NATIVE_TRACE_BYTES * sizeof(*trace.values));
        result = protected_call(body, a, b, c, handler, (uintptr_t)low, (uintptr_t)high,
                                loaded_code, (uintptr_t)stack_low, (uintptr_t)stack_high, &trace);
        free(trace.values);
        release_fault_handlers();
    }
    if (memory) {
#ifdef __APPLE__
        if (prior.ss_size < (size_t)MINSIGSTKSZ)
            prior.ss_size = alt.ss_size;
#endif
        if (sigaltstack(&prior, NULL) != 0) {
            perror("bbcp: restoring alternate signal stack");
            abort();
        }
        free(memory);
    }
    return result;
#else
    (void)body; (void)a; (void)b; (void)c; (void)handler; (void)low; (void)high; (void)loaded_code;
    return -1;
#endif
}

int bbcp_kernel_try_native(BbTryHandler body, long long a, long long b, long long c,
                           BbTrapHandler handler, long long low, long long high)
{
    return try_native(body, a, b, c, handler, low, high, 0);
}

int bbcp_kernel_native_context(long long *pc, long long *sp, long long *fp)
{
    if (!pc || !sp || !fp || !native_context.pc) return 0;
    *pc = native_context.pc; *sp = native_context.sp; *fp = native_context.fp;
    return 1;
}

int bbcp_kernel_trap_frame(int index, long long *pc, long long *fp)
{
    if (!active_trace || index < 0 || !pc || !fp) return -1;
    if (index >= active_trace->count) return active_trace->truncated ? -2 : 0;
    *pc = (long long)atomic_load_explicit(&active_trace->frames[index].pc, memory_order_relaxed);
    *fp = (long long)atomic_load_explicit(&active_trace->frames[index].fp, memory_order_relaxed);
    return 1;
}

static int valid_trap_width(int width)
{
    return width == 1 || width == 2 || width == 4 || width == 8;
}

/* Read little-endian bytes from a copied frame. A failure leaves the
 * destination untouched. No saved pointer is followed. */
int bbcp_kernel_trap_value(int index, int offset, int width, long long *value)
{
    if (!active_trace || index < 0 || index >= active_trace->count || !value ||
        !valid_trap_width(width)) return 0;
    const NativeFrame *frame = &active_trace->frames[index];
    int length = frame->length;
    if (offset < -length || offset > -width) return 0;
    int start = frame->start + length + offset;
    uint64_t bits = 0;
    for (int i = 0; i < width; ++i) {
        uint64_t byte = atomic_load_explicit(&active_trace->values[start + i], memory_order_relaxed);
        bits |= byte << (8 * i);
    }
    memcpy(value, &bits, sizeof bits);
    return 1;
}

/* Use the saved address only as a key into this snapshot. Restrict
 * lookups to the requesting frame and its callers. */
int bbcp_kernel_trap_indirect_at(int index, int offset, int displacement, int width,
                                 long long *value)
{
    long long saved_address;
    if (!value || displacement < 0 || !valid_trap_width(width) ||
        !bbcp_kernel_trap_value(index, offset, 8, &saved_address)) return 0;
    uintptr_t target = (uintptr_t)(uint64_t)saved_address;
    if (target == 0 || target > UINTPTR_MAX - (uintptr_t)displacement) return 0;
    target += (uintptr_t)displacement;
    for (int i = index; i < active_trace->count; ++i) {
        const NativeFrame *frame = &active_trace->frames[i];
        uintptr_t fp = atomic_load_explicit(&frame->fp, memory_order_relaxed);
        if (target >= fp) continue;
        uintptr_t distance = fp - target;
        if (distance >= (uintptr_t)width && distance <= (uintptr_t)frame->length)
            return bbcp_kernel_trap_value(i, -(int)distance, width, value);
    }
    return 0;
}

int bbcp_kernel_trap_indirect(int index, int offset, int width, long long *value)
{
    return bbcp_kernel_trap_indirect_at(index, offset, 0, width, value);
}

int bbcp_kernel_try_address(long long body, long long a, long long b, long long c,
                            long long handler)
{
    return bbcp_kernel_try((BbTryHandler)(uintptr_t)body, a, b, c,
                          (BbTrapHandler)(uintptr_t)handler);
}

int bbcp_kernel_try_native_address(long long body, long long a, long long b, long long c,
                                  long long handler, long long low, long long high)
{
    return try_native((BbTryHandler)(uintptr_t)body,a,b,c,
                      (BbTrapHandler)(uintptr_t)handler,low,high,1);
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
    active_trace = NULL;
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
    siglongjmp(scope->env, 1);
}
