/* Initial native image relocations cannot call Kernel.LoadDll before
 * SetPlatform. Resolve the built-in foreign imports from a closed table,
 * independent of dyld search paths and the dynamic CP module loader. */
#include "kernel.h"
#include <stdint.h>
#include <string.h>

long long bbcp_bootstrap_symbol(const char *library, const char *symbol)
{
    if (!library || !symbol) return 0;
    if (*library == '$') ++library; /* serialized OCF import prefix */
    if (strcmp(library,"bbcp-kernel")) return 0;
#define ENTRY(fn) if (!strcmp(symbol,#fn)) return (long long)(uintptr_t)&fn;
    ENTRY(bbcp_platform_file_open)
    ENTRY(bbcp_platform_file_new)
    ENTRY(bbcp_platform_file_write)
    ENTRY(bbcp_platform_file_sync)
    ENTRY(bbcp_platform_file_delete)
    ENTRY(bbcp_platform_file_move)
    ENTRY(bbcp_platform_file_same)
    ENTRY(bbcp_platform_dir_open)
    ENTRY(bbcp_platform_dir_next)
    ENTRY(bbcp_platform_dir_close)
    ENTRY(bbcp_platform_open_read)
    ENTRY(bbcp_platform_read_at)
    ENTRY(bbcp_platform_close_read)
    ENTRY(bbcp_platform_page_size)
    ENTRY(bbcp_platform_map)
    ENTRY(bbcp_platform_protect)
    ENTRY(bbcp_platform_unmap)
    ENTRY(bbcp_platform_readable)
    ENTRY(bbcp_platform_time)
    ENTRY(bbcp_platform_load_time)
    ENTRY(bbcp_platform_string)
    ENTRY(bbcp_platform_ln)
    ENTRY(bbcp_platform_exit)
    ENTRY(bbcp_gtk_connect_expose)
    ENTRY(bbcp_gtk_connect_key)
    ENTRY(bbcp_gtk_key_data)
    ENTRY(bbcp_net_ioctl)
    ENTRY(bbcp_kernel_load_library)
    ENTRY(bbcp_kernel_library_symbol)
    ENTRY(bbcp_kernel_fpu)
    ENTRY(bbcp_kernel_stack)
    ENTRY(bbcp_kernel_call)
    ENTRY(bbcp_kernel_call_signature)
    ENTRY(bbcp_kernel_call_signature_cp)
    ENTRY(bbcp_kernel_scan_roots_address)
    ENTRY(bbcp_kernel_scan_roots)
    ENTRY(bbcp_kernel_try)
    ENTRY(bbcp_kernel_try_address)
    ENTRY(bbcp_kernel_try_native)
    ENTRY(bbcp_kernel_try_native_address)
    ENTRY(bbcp_kernel_register_code)
    ENTRY(bbcp_kernel_native_context)
    ENTRY(bbcp_kernel_trap_info)
    ENTRY(bbcp_kernel_trap_frame)
    ENTRY(bbcp_kernel_trap_value)
    ENTRY(bbcp_kernel_trap_indirect)
    ENTRY(bbcp_kernel_trap_indirect_at)
    ENTRY(bbcp_kernel_raise)
#undef ENTRY
    return 0;
}
