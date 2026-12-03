#include "kernel.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

int main(void)
{
    int p = bbcp_platform_page_size();
    assert(p >= 4096);
    assert(!bbcp_platform_map(-1));
    long long base = bbcp_platform_map(3LL*p);
    assert(base && base%p == 0);
    unsigned char *mem = (void *)(uintptr_t)base;
    for (int i=0;i<3*p;i++) assert(mem[i]==0);
    assert(bbcp_platform_readable(base,base+3*p-1));
    assert(!bbcp_platform_protect(base+1,p,0));
    assert(bbcp_platform_protect(base,p,0));
#if defined(__aarch64__)
    /* mov w0,#37; ret */
    const uint32_t code[] = {0x528004a0,0xd65f03c0};
    memcpy(mem+p,code,sizeof code);
#endif
    assert(bbcp_platform_protect(base+p,p,1));
#if defined(__aarch64__)
    int (*f)(void) = (int (*)(void))(uintptr_t)(base+p);
    assert(f()==37);
#endif
    mem[2*p]=42;
    assert(bbcp_platform_unmap(base,p,0));
    assert(!bbcp_platform_readable(base,base));
    assert(!bbcp_platform_readable(base,base+3*p-1));
    assert(bbcp_platform_readable(base+p,base+3*p-1));
    assert(bbcp_platform_unmap(base,p,1));
    assert(bbcp_platform_unmap(base+p,p,1));
    assert(bbcp_platform_unmap(base+2*p,p,1));
    long long t=bbcp_platform_time();
    assert(t>=0 && bbcp_platform_time()>=t);
    int16_t out[6];
    assert(bbcp_platform_load_time((long long)(uintptr_t)out));
    assert(out[0]>=2020 && out[1]>=1 && out[1]<=12 && out[2]>=1 && out[2]<=31);
    assert(bbcp_bootstrap_symbol("bbcp-kernel","bbcp_platform_map")==
        (long long)(uintptr_t)&bbcp_platform_map);
    assert(bbcp_bootstrap_symbol("bbcp-kernel","bbcp_kernel_scan_roots_address"));
    assert(bbcp_bootstrap_symbol("$bbcp-kernel","bbcp_platform_map")==
        (long long)(uintptr_t)&bbcp_platform_map);
    const uint16_t lib[]={'b','b','c','p','-','k','e','r','n','e','l',0};
    const uint16_t sym[]={'b','b','c','p','_','p','l','a','t','f','o','r','m','_','m','a','p',0};
    assert(bbcp_kernel_load_library((long long)(uintptr_t)lib,12));
    assert(bbcp_kernel_library_symbol((long long)(uintptr_t)lib,12,(long long)(uintptr_t)sym,18)==
        (long long)(uintptr_t)&bbcp_platform_map);
    assert(!bbcp_bootstrap_symbol("other","bbcp_platform_map"));
    assert(!bbcp_bootstrap_symbol("bbcp-kernel","not_exported"));
    int fds[2];
    assert(pipe(fds)==0);
    int saved=dup(STDERR_FILENO);
    assert(saved>=0 && dup2(fds[1],STDERR_FILENO)>=0);
    close(fds[1]);
    const uint16_t message[]={'A',0xe9,0xd83d,0xde00,0xd800,0};
    bbcp_platform_string((long long)(uintptr_t)message,6);
    bbcp_platform_ln();
    assert(dup2(saved,STDERR_FILENO)>=0); close(saved);
    char output[32];
    const char expected[]="A\xc3\xa9\xf0\x9f\x98\x80\xef\xbf\xbd\n";
    ssize_t n=read(fds[0],output,sizeof output);
    close(fds[0]);
    assert(n==(ssize_t)(sizeof expected-1) && !memcmp(output,expected,(size_t)n));
    pid_t child=fork();
    assert(child>=0);
    if (!child) bbcp_platform_exit(37);
    int status;
    assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==37);
    puts("Platform mapping, W^X, read checks, time, bootstrap symbols, exit: OK");
    return 0;
}
