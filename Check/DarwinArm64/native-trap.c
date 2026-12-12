#define _POSIX_C_SOURCE 200809L
#include "kernel.h"
#include <assert.h>
#include <stdint.h>
#include <signal.h>
#include <stddef.h>
#include <unistd.h>
#include <sys/wait.h>

extern void trap_brk(long long,long long,long long), trap_fault(long long,long long,long long),
    trap_good(long long,long long,long long), trap_cycle(long long,long long,long long),
    trap_deep(long long,long long,long long), trap_values(long long,long long,long long),
    trap_value_budget(long long,long long,long long), trap_value_refs(long long,long long,long long);
extern char trap_start[], trap_end[], trap_other_end[];
extern void trap_other(long long,long long,long long);
static int expected, reports, nested_reports, trace_error, trace_count, want_values;
static uintptr_t expected_low, expected_high;
static void existing_handler(int sig) { (void)sig; }

static void no_snapshot(long long a, long long b, long long c)
{
    (void)a; (void)b; (void)c;
    long long pc, fp;
    assert(bbcp_kernel_trap_frame(0,&pc,&fp)==-1);
    assert(!bbcp_kernel_trap_value(0,-8,8,&pc));
    assert(!bbcp_kernel_trap_indirect(0,-8,8,&pc));
}

static void raise_software(long long a, long long b, long long c)
{
    (void)a; (void)b; (void)c;
    bbcp_kernel_raise(42, 17);
}

static void report_software(void)
{
    long long pc, sp, fp, value;
    int error, recursive;
    assert(bbcp_kernel_trap_info(&pc,&sp,&fp,&error,&value,&recursive));
    assert(pc && sp && fp && error == 42 && value == 17 && !recursive);
    no_snapshot(0,0,0);
    ++reports;
}

static void report_nested_software(void)
{
    long long pc, sp, fp, value;
    int error, recursive;
    assert(bbcp_kernel_trap_info(&pc,&sp,&fp,&error,&value,&recursive));
    assert(pc && sp && fp && error == 42 && value == 17 && recursive);
    no_snapshot(0,0,0);
    ++nested_reports;
}

static void check_nested_snapshot(long long pc, long long fp, long long unused)
{
    (void)unused;
    long long frame_pc, frame_fp;
    assert(bbcp_kernel_trap_frame(0,&frame_pc,&frame_fp)==1 && frame_pc==pc && frame_fp==fp);
    assert(bbcp_kernel_try(raise_software,0,0,0,report_nested_software)==0);
    assert(bbcp_kernel_trap_frame(0,&frame_pc,&frame_fp)==1 && frame_pc==pc && frame_fp==fp);
}

static void report(void)
{
    long long pc, sp, fp, value, rawpc, rawsp, rawfp;
    int error, recursive;
    assert(bbcp_kernel_trap_info(&pc,&sp,&fp,&error,&value,&recursive));
    assert(error == expected && !sp && !fp);
    assert(bbcp_kernel_native_context(&rawpc,&rawsp,&rawfp));
    assert(rawpc == pc && rawsp && (uintptr_t)pc >= expected_low &&
           (uintptr_t)pc < expected_high);
    long long frame_pc, frame_fp, prev_fp = 0;
    int count = 0, status;
    while ((status = bbcp_kernel_trap_frame(count,&frame_pc,&frame_fp)) == 1) {
        assert(count < 64);
        if (!count) assert(frame_pc == rawpc && frame_fp == rawfp);
        else assert(frame_fp > prev_fp && frame_pc % 4 == 0);
        prev_fp = frame_fp;
        ++count;
    }
    assert(status == trace_error && count == trace_count);
    assert(bbcp_kernel_try(check_nested_snapshot,rawpc,rawfp,0,NULL)==1);
    if (want_values == 1) {
        long long value = 0;
        assert(bbcp_kernel_trap_value(0,-8,8,&value) && (uint64_t)value==UINT64_C(0xfedcba9876543210));
        assert(bbcp_kernel_trap_value(0,-1024,4,&value) && value==0x76543210);
        assert(bbcp_kernel_trap_value(0,-8,1,&value) && value==0x10);
        assert(!bbcp_kernel_trap_value(0,-1032,8,&value));
        assert(!bbcp_kernel_trap_value(0,-4,8,&value));
        assert(!bbcp_kernel_trap_value(0,-8,3,&value));
        assert(!bbcp_kernel_trap_value(-1,-8,8,&value));
        assert(!bbcp_kernel_trap_value(64,-8,8,&value) && value==0x10);
    } else if (want_values == 2) {
        long long value = -1;
        assert(bbcp_kernel_trap_value(0,-8,8,&value) && value==0);
        assert(bbcp_kernel_trap_value(7,-8,8,&value) && value==7);
        assert(!bbcp_kernel_trap_value(8,-8,8,&value) && value==7);
        assert(bbcp_kernel_trap_frame(10,&frame_pc,&frame_fp)==1);
    } else if (want_values == 3) {
        long long value = -1;
        assert(bbcp_kernel_trap_indirect(0,-8,4,&value) && value==0x3210);
        assert(bbcp_kernel_trap_indirect_at(0,-8,1,1,&value) && value==0x32);
        assert(!bbcp_kernel_trap_indirect_at(0,-8,-1,1,&value) && value==0x32);
        assert(!bbcp_kernel_trap_indirect_at(0,-16,4,8,&value) && value==0x32);
        assert(bbcp_kernel_trap_indirect(0,-32,8,&value) && value==0x7654);
        assert(!bbcp_kernel_trap_indirect(0,-16,8,&value)); /* crosses FP */
        assert(!bbcp_kernel_trap_indirect(0,-24,8,&value)); /* beyond budget */
        assert(!bbcp_kernel_trap_indirect(0,-40,8,&value)); /* nil */
        assert(!bbcp_kernel_trap_indirect(1,-24,8,&value)); /* younger frame */
        assert(!bbcp_kernel_trap_indirect(0,-4,4,&value));  /* partial address */
        assert(!bbcp_kernel_trap_indirect(0,-8,3,&value));
        assert(!bbcp_kernel_trap_indirect(-1,-8,8,&value) && value==0x7654);
    }
    assert(bbcp_kernel_trap_frame(0,&frame_pc,&frame_fp)==1 && frame_pc==rawpc);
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
    expected=138; trace_count=1;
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
    expected_low=(uintptr_t)trap_start; expected_high=(uintptr_t)trap_end;
    trace_error=-2;
    assert(call(trap_cycle)==0 && reports==5);
    trace_count=64;
    assert(call(trap_deep)==0 && reports==6);
    trace_error=0; trace_count=1; want_values=1;
    assert(call(trap_values)==0 && reports==7);
    trace_count=11; want_values=2;
    assert(call(trap_value_budget)==0 && reports==8);
    trace_count=2; want_values=3;
    assert(call(trap_value_refs)==0 && reports==9);
    assert(nested_reports==reports);
    long long p,s,f;
    assert(bbcp_kernel_trap_frame(0,&p,&f)==-1);
    assert(!bbcp_kernel_native_context(&p,&s,&f));
    assert(!bbcp_kernel_trap_value(0,-8,8,&p));
    assert(bbcp_kernel_try(raise_software,0,0,0,report_software)==0 && reports==10);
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
