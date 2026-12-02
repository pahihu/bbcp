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
