#define _POSIX_C_SOURCE 200809L
#include "kernel.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>

static int move(const char *from,const char *to)
{
    uint16_t a[1024],b[1024];
    size_t ac=strlen(from)+1,bc=strlen(to)+1;
    assert(ac<=1024 && bc<=1024);
    for (size_t i=0;i<ac;i++) a[i]=(unsigned char)from[i];
    for (size_t i=0;i<bc;i++) b[i]=(unsigned char)to[i];
    return bbcp_platform_file_move((long long)(uintptr_t)a,(int)ac,
                                   (long long)(uintptr_t)b,(int)bc,1);
}

static void test_file_replace(void)
{
    char from[]="/tmp/bbcp-from-XXXXXX",to[]="/tmp/bbcp-to-XXXXXX";
    int fd=mkstemp(from); assert(fd>=0);
    assert(write(fd,"new",3)==3 && close(fd)==0);
    fd=mkstemp(to); assert(fd>=0);
    assert(write(fd,"old",3)==3 && close(fd)==0);
    assert(chmod(to,0400)==0);
    assert(move(from,to)==4 && access(from,F_OK)==0);
    char data[4]={0};
    FILE *f=fopen(to,"rb"); assert(f && fread(data,1,3,f)==3 && fclose(f)==0);
    assert(!strcmp(data,"old"));
    assert(chmod(to,0600)==0);
    assert(move(from,to)==0 && access(from,F_OK)!=0);
    f=fopen(to,"rb"); assert(f && fread(data,1,3,f)==3 && fclose(f)==0);
    assert(!strcmp(data,"new"));
    assert(symlink(to,from)==0);
    assert(move(to,from)==3 && access(to,F_OK)==0);
    assert(unlink(from)==0);
    assert(move(to,from)==0 && access(to,F_OK)!=0);
    assert(unlink(from)==0);
    puts("Files.ask: writable replacement, protected file and symlink refusal, new destination: OK");
}

int main(void)
{
    test_file_replace();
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
    char file[]="/tmp/bbcp-read-XXXXXX";
    int fd=mkstemp(file); assert(fd>=0);
    assert(write(fd,"abcdef",6)==6 && close(fd)==0);
    uint16_t path[sizeof file];
    for (size_t i=0;i<sizeof file;i++) path[i]=(unsigned char)file[i];
    int size=-1;
    fd=bbcp_platform_open_read((long long)(uintptr_t)path,sizeof file,&size);
    assert(fd>=0 && size==6);
    char bytes[8]={0};
    assert(bbcp_platform_read_at(fd,2,(long long)(uintptr_t)bytes,4)==4);
    assert(!memcmp(bytes,"cdef",4));
    assert(bbcp_platform_read_at(fd,5,(long long)(uintptr_t)bytes,4)==1 && bytes[0]=='f');
    assert(bbcp_platform_read_at(fd,6,(long long)(uintptr_t)bytes,1)==0);
    assert(bbcp_platform_read_at(fd,-1,(long long)(uintptr_t)bytes,1)==-1);
    bbcp_platform_close_read(fd);
    assert(unlink(file)==0);
    assert(bbcp_platform_open_read((long long)(uintptr_t)path,sizeof file,&size)<0);
    const uint16_t invalid[]={0xd800,0};
    assert(bbcp_platform_open_read((long long)(uintptr_t)invalid,2,&size)<0);
    assert(bbcp_platform_open_read((long long)(uintptr_t)path,sizeof file-1,&size)<0);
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
    fflush(stdout);
    pid_t child=fork();
    assert(child>=0);
    if (!child) bbcp_platform_exit(37);
    int status;
    assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==37);
    puts("Platform mapping, W^X, read checks, time, read-only files, bootstrap symbols, exit: OK");
    return 0;
}
