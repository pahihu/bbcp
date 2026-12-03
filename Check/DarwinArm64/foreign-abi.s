// AArch64 instruction witnesses for fixed-signature Darwin ABI.
// Fixed offsets are consumed by the independent OCF reader.
.text
.p2align 2
.org 0
sqrt:
    fsqrt d0,d0
    ret
.org 64
frexp:
    fmov d1,#8.0
    fcmp d0,d1
    b.ne bad
    mov w2,#4
    str w2,[x0]
    fmov d0,#0.5
    ret
.org 128
mix:
    add w0,w0,w1
    add w0,w0,w2
    add w0,w0,w3
    add w0,w0,w4
    add w0,w0,w5
    add w0,w0,w6
    add w0,w0,w7
    ldrsh w1,[sp]
    ldr w2,[sp,#4]
    ldr x3,[sp,#8]
    add w0,w0,w1
    add w0,w0,w2
    add x0,x3,w0,sxtw
    ret
.org 192
floats:
    fadd d0,d0,d1
    fadd d0,d0,d2
    fadd d0,d0,d3
    fadd d0,d0,d4
    fadd d0,d0,d5
    fadd d0,d0,d6
    fadd d0,d0,d7
    ldr d1,[sp]
    ldr s2,[sp,#8]
    fcvt d2,s2
    fadd d0,d0,d1
    fadd d0,d0,d2
    ret
.org 256
identity:
    ret
.org 320
negative_byte:
    // ABI guarantees only low bits of a narrow return value.
    mov w0,#249
    ret
bad:
    brk #20
