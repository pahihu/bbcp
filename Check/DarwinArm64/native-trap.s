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
/* The last 1024 bytes below FP are captured; the next slot is outside. */
.global trap_values
trap_values:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    sub sp, sp, #1040
    movz x0, #0x3210
    movk x0, #0x7654, lsl #16
    movk x0, #0xba98, lsl #32
    movk x0, #0xfedc, lsl #48
    str x0, [sp, #16]
    stur x0, [x29, #-8]
    brk #138
    add sp, sp, #1040
    ldp x29, x30, [sp], #16
    ret
/* Eleven frames use up the value budget before the frame-count limit. */
.global trap_value_budget
trap_value_budget:
    mov x0, #10
3:
    stp x29, x30, [sp, #-16]!
    mov x29, sp
    sub sp, sp, #1024
    stur x0, [x29, #-8]
    cbz x0, 4f
    sub x0, x0, #1
    bl 3b
    add sp, sp, #1024
    ldp x29, x30, [sp], #16
    ret
4:
    brk #138
    add sp, sp, #1024
    ldp x29, x30, [sp], #16
    ret
trap_end:

.global trap_other, trap_other_end
trap_other:
    brk #138
    ret
trap_other_end:
