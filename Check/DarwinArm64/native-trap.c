#define _POSIX_C_SOURCE 200809L
#include "kernel.h"
#include <assert.h>
#include <stdint.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>

extern void trap_brk(long long,long long,long long), trap_fault(long long,long long,long long),
    trap_good(long long,long long,long long);
extern char trap_start[], trap_end[];
static int expected, reports;
static void existing_handler(int sig) { (void)sig; }

static void report(void)
{
    long long pc, sp, fp, value, rawpc, rawsp, rawfp;
    int error, recursive;
    assert(bbcp_kernel_trap_info(&pc,&sp,&fp,&error,&value,&recursive));
    assert(error == expected && !sp && !fp);
    assert(bbcp_kernel_native_context(&rawpc,&rawsp,&rawfp));
    assert(rawpc == pc && rawsp && (uintptr_t)pc >= (uintptr_t)trap_start &&
           (uintptr_t)pc < (uintptr_t)trap_end);
    ++reports;
}

static int call(BbTryHandler f)
{
    return bbcp_kernel_try_native_address((long long)(uintptr_t)f,0,0,0,(long long)(uintptr_t)report,
        (long long)(uintptr_t)trap_start,(long long)(uintptr_t)trap_end);
}

int main(void)
{
    struct sigaction existing = {0}, old;
    existing.sa_handler = existing_handler;
    sigemptyset(&existing.sa_mask);
    assert(sigaction(SIGTRAP,&existing,&old)==0);
    assert(call(trap_good)==-1 && reports==0);
    assert(sigaction(SIGTRAP,&old,0)==0);
    expected=138;
    assert(call(trap_brk)==0 && reports==1);
    expected=203;
    assert(call(trap_fault)==0 && reports==2);
    assert(call(trap_good)==1 && reports==2);
    expected=138;
    assert(call(trap_brk)==0 && reports==3);
    long long p,s,f;
    assert(!bbcp_kernel_native_context(&p,&s,&f));
    pid_t child=fork();
    assert(child>=0);
    if (!child) {
        /* No protected scope: don't turn an arbitrary fault into a success. */
        trap_brk(0,0,0);
        _exit(111);
    }
    int status;
    assert(waitpid(child,&status,0)==child);
    assert(WIFSIGNALED(status) && WTERMSIG(status)==SIGTRAP);
    return 0;
}
