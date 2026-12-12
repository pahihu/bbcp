.text
.p2align 2
.global trap_start, trap_end, trap_brk, trap_fault, trap_good
trap_start:
trap_brk:
    brk #138
    ret
trap_fault:
    mov x0,#0
    ldr x0,[x0]
    ret
trap_good:
    ret
.global trap_cycle, trap_deep
trap_cycle:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    str x29, [sp]
    brk #138
    ldp x29, x30, [sp], #16
    ret

trap_deep:
    mov x0, #80
1:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    cbz x0, 2f
    sub x0, x0, #1
    bl 1b
    ldp x29, x30, [sp], #16
    ret
2:
    brk #138
    ldp x29, x30, [sp], #16
    ret
trap_end:

.global trap_other, trap_other_end
trap_other:
    brk #138
    ret
trap_other_end:
