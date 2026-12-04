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
trap_end:

.global trap_other, trap_other_end
trap_other:
    brk #138
    ret
trap_other_end:
