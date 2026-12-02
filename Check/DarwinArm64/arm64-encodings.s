// Independent assembler oracle for DevCPLarm64's emitted words.
.text
movz x3, #0x1234, lsl #32
movn w2, #1, lsl #16
movk x4, #0xabcd, lsl #48
adds x1, x2, x3, lsl #2
subs w4, w5, w6, asr #7
add x9, sp, x10, uxtx
sub sp, sp, #1, lsl #12
cmp x10, #0
eor x3, x4, x5, ror #13
bic w2, w3, w4, lsl #5
lsl x1, x2, #7
lsr w3, w4, #31
asr x5, x6, #63
sxtw x2, w1
smaddl x5, w1, w2, x3
umaddl x5, w1, w2, x3
smulh x5, x1, x2
umulh x5, x1, x2
madd x6, x2, x3, x4
msub w6, w2, w3, w4
sdiv x0, x1, x2
udiv w0, w1, w2
csel x1, x2, x3, lt
ldrb w2, [x3, #4095]
strh w2, [x3, #8190]
ldr x3, [x4, #32760]
ldur x3, [x4, #-8]
ldur d0, [x1, #28]
stur s0, [x1, #-7]
stp x29, x30, [sp, #-16]!
ldp x29, x30, [sp], #16
stp d8, d9, [sp, #-16]!
ldp d8, d9, [sp], #16
b .+4
bl .-4
b.eq .+8
cbnz x0, .+12
cbz w1, .-8
br x16
blr x17
ret
adr x9, .+17
adrp x9, 0
ldr x9, .+8
ldr d9, .-4
fadd d0, d1, d2
fsub s0, s1, s2
fmul d0, d1, d2
fdiv s0, s1, s2
fcmp d1, d2
fmov d0, d1
scvtf d0, x1
fcvtzs x0, d1
fmov x0, d1
fmov d1, x0
fmov w0, s1
fmov s1, w0
uxtb w3, w1
ror x0, x1, x2
ldrsb x0, [x1, #15]
ldursh w2, [x3, #-3]
ldrsw x0, [x1, #12]
fcvt d0, s1
fcvt s0, d1
brk #138
svc #0
nop
