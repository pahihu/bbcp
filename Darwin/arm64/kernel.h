#ifndef BBCP_DARWIN_KERNEL_H
#define BBCP_DARWIN_KERNEL_H

/* Initial image resolver; accepts exact ASCII OCF import names. */
long long bbcp_bootstrap_symbol(const char *library, const char *symbol);

/* Concrete Kernel.Platform OS bridge. */
int bbcp_platform_file_open(long long addr,int count,int shared,int *size);
int bbcp_platform_file_new(long long addr,int count,long long out,int cap,int anonymous);
int bbcp_platform_file_write(int fd,int pos,long long address,int count);
int bbcp_platform_file_sync(int fd);
int bbcp_platform_file_delete(long long addr,int count);
int bbcp_platform_file_move(long long a,int ac,long long b,int bc,int ask);
int bbcp_platform_file_same(long long a,int ac,long long b,int bc);
long long bbcp_platform_dir_open(long long addr,int count);
int bbcp_platform_dir_next(long long handle,long long name,int cap,long long info);
void bbcp_platform_dir_close(long long handle);
int bbcp_platform_open_read(long long address, int count, int *size);
int bbcp_platform_read_at(int fd, int pos, long long address, int count);
void bbcp_platform_close_read(int fd);
int bbcp_platform_page_size(void);
long long bbcp_platform_map(long long size);
int bbcp_platform_protect(long long addr, long long size, int executable);
int bbcp_platform_unmap(long long addr, long long size, int release);
int bbcp_platform_readable(long long from, long long to);
long long bbcp_platform_time(void);
int bbcp_platform_load_time(long long address);
void bbcp_platform_string(long long address, int count);
void bbcp_platform_ln(void);
_Noreturn void bbcp_platform_exit(int code);
/* These numbers are also the Component Pascal DarwinKernel argument kinds. */
enum BbCallKind {
    BB_CALL_VOID, BB_CALL_I8, BB_CALL_U8, BB_CALL_I16, BB_CALL_U16,
    BB_CALL_I32, BB_CALL_U32, BB_CALL_I64, BB_CALL_POINTER,
    BB_CALL_FLOAT, BB_CALL_DOUBLE
};

/* Foreign library interface uses bounded CP CHAR strings and full addresses.
 * Loaded libraries remain pinned until process termination. */
long long bbcp_gtk_connect_expose(long long widget, long long callback);
long long bbcp_gtk_connect_key(long long widget, long long callback);
int bbcp_net_ioctl(int fd, int request, void *arg);
int bbcp_gtk_key_data(long long event, int *key, int *state);
int bbcp_kernel_load_library(long long name, int count);
long long bbcp_kernel_library_symbol(long long library, int library_count,
                                    long long symbol, int symbol_count);
int bbcp_kernel_fpu(void);
int bbcp_kernel_stack(long long *low, long long *high);
int bbcp_kernel_call(long long target, int result_kind, long long kinds,
                     long long values, int count, long long *result);

/* Kernel.Signature as serialized by DevCPE.OutSignature (64-bit OCF):
 * 8-byte result descriptor, 4-byte count, then count packed (id, descriptor)
 * pairs of 4 and 8 bytes. Non-immediate descriptors must be valid resident
 * Kernel.Type objects; this entry point is not an untrusted OCF parser.
 * Values follow Kernel.Call's flattened address/tag and address/length ABI.
 */
int bbcp_kernel_call_signature(long long target, long long signature,
                              int signature_bytes, long long values,
                              int count, long long *result);

/* Direct native CP ABI; never use the bootstrap C aggregate convention. */
int bbcp_kernel_call_signature_cp(long long target, long long signature,
                                 int signature_bytes, long long values,
                                 int count, long long *result);

/* Visit conservative roots without allocating or changing the existing heap.
 * The visitor must not collect recursively or retain addresses into this frame.
 * Stack bounds are those of the calling thread; only that thread is scanned.
 * Returns zero if the stack cannot be scanned safely (caller must not sweep).
 */
typedef void (*BbRootVisitor)(long long candidate);
int bbcp_kernel_scan_roots(BbRootVisitor visit);
int bbcp_kernel_scan_roots_address(long long visit);

/* Software traps are delivered on the still-live CP activation stack.
 * Only a protected call may recover. Native hardware faults use the
 * explicitly bounded generated-code entry point below. */
typedef void (*BbTryHandler)(long long, long long, long long);
typedef void (*BbTrapHandler)(void);
int bbcp_kernel_try(BbTryHandler body, long long a, long long b, long long c,
                    BbTrapHandler handler);
/* 1=success, 0=trapped, -1=unsupported/setup failure.
 * [low,high) must be mapped readable executable generated ARM64 code.
 * Hardware reporting occurs after unwinding; raw context is diagnostic only. */
int bbcp_kernel_try_native(BbTryHandler body, long long a, long long b, long long c,
                           BbTrapHandler handler, long long low, long long high);
/* Trusted linked CP modules and loader-owned RX ranges on the CP thread;
 * dynamic ranges are revoked at protection/unmap. */
int bbcp_kernel_register_code(long long low, long long high);
void bbcp_kernel_unregister_code(long long low, long long high);
/* The CP adapter also accepts faults within currently registered OCF code. */
int bbcp_kernel_try_native_address(long long body, long long a, long long b, long long c,
                                  long long handler, long long low, long long high);
int bbcp_kernel_native_context(long long *pc, long long *sp, long long *fp);
/* Snapshot indices start at the exception PC. Frame PCs after that refer
 * to call instructions. FP is displayed only. 1=frame, 0=end, -1=no
 * snapshot/invalid request, -2=unsafe or truncated chain. */
int bbcp_kernel_trap_frame(int index, long long *pc, long long *fp);
int bbcp_kernel_trap_value(int index, int offset, int width, long long *value);
int bbcp_kernel_trap_indirect(int index, int offset, int width, long long *value);
int bbcp_kernel_trap_indirect_at(int index, int offset, int displacement, int width, long long *value);
int bbcp_kernel_try_address(long long body, long long a, long long b, long long c,
                            long long handler);
int bbcp_kernel_trap_info(long long *pc, long long *sp, long long *fp,
                          int *error, long long *value, int *recursive);
_Noreturn void bbcp_kernel_raise(int error, long long value);
#endif
