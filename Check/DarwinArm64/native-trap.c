#define _POSIX_C_SOURCE 200809L
#include "kernel.h"
#include <assert.h>
#include <stdint.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>

extern void trap_brk(long long,long long,long long), trap_fault(long long,long long,long long),
    trap_good(long long,long long,long long);
extern char trap_start[], trap_end[], trap_other_end[];
extern void trap_other(long long,long long,long long);
static int expected, reports;
static uintptr_t expected_low, expected_high;
static void existing_handler(int sig) { (void)sig; }

static void report(void)
{
    long long pc, sp, fp, value, rawpc, rawsp, rawfp;
    int error, recursive;
    assert(bbcp_kernel_trap_info(&pc,&sp,&fp,&error,&value,&recursive));
    assert(error == expected && !sp && !fp);
    assert(bbcp_kernel_native_context(&rawpc,&rawsp,&rawfp));
    assert(rawpc == pc && rawsp && (uintptr_t)pc >= expected_low &&
           (uintptr_t)pc < expected_high);
    ++reports;
}

static int call(BbTryHandler f)
{
    return bbcp_kernel_try_native_address((long long)(uintptr_t)f,0,0,0,(long long)(uintptr_t)report,
        (long long)(uintptr_t)trap_start,(long long)(uintptr_t)trap_end);
}

int main(void)
{
    expected_low=(uintptr_t)trap_start; expected_high=(uintptr_t)trap_end;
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
    /* A different loaded module is eligible only through the CP adapter. */
    expected_low=(uintptr_t)trap_other; expected_high=(uintptr_t)trap_other_end;
    assert(bbcp_kernel_register_code(expected_low,expected_high));
    assert(call(trap_other)==0 && reports==4);
    bbcp_kernel_unregister_code(expected_low,expected_high);
    pid_t revoked=fork();
    assert(revoked>=0);
    if (!revoked) {
        call(trap_other);
        _exit(111);
    }
    int revoked_status;
    assert(waitpid(revoked,&revoked_status,0)==revoked);
    assert(WIFSIGNALED(revoked_status) && WTERMSIG(revoked_status)==SIGTRAP);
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
