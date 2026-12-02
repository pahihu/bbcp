#ifndef BBCP_DARWIN_KERNEL_H
#define BBCP_DARWIN_KERNEL_H

/* These numbers are also the Component Pascal DarwinKernel argument kinds. */
enum BbCallKind {
    BB_CALL_VOID, BB_CALL_I8, BB_CALL_U8, BB_CALL_I16, BB_CALL_U16,
    BB_CALL_I32, BB_CALL_U32, BB_CALL_I64, BB_CALL_POINTER,
    BB_CALL_FLOAT, BB_CALL_DOUBLE
};

int bbcp_kernel_fpu(void);
int bbcp_kernel_stack(long long *low, long long *high);
int bbcp_kernel_call(long long target, int result_kind, long long kinds,
                     long long values, int count, long long *result);
#endif
