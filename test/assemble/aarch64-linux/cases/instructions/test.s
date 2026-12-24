sub sp, sp, #30
sub wsp, wsp, #29
sub x30, x30, #28
sub sp, sp, #30, lsl #12
sub wsp, wsp, #29, lsl #12
sub x30, x30, #28, lsl #12

stp x1, x2, [sp]
stp x1, x2, [sp, #8]
stp x1, x2, [sp], #8
stp x1, x2, [sp, #8]!
stp w1, w2, [sp]
stp w1, w2, [sp, #8]
stp w1, w2, [sp], #8
stp w1, w2, [sp, #8]!

stp q1, q2, [sp, #16]!

mov x7, x8
mov w7, w8
mov x7, sp
mov sp, x7
mov w7, wsp
mov wsp, w7

str x7, [sp, #8]
str x7, [sp], #8
str x7, [sp, #8]!
str w7, [sp, #8]
str w7, [sp], #8
str w7, [sp, #8]!

mov x0, #0
mov x0, #3
mov x0, #0x20000000
mov x0, #0x80000000
mov x0, #0x7FFFFFFF
mov x0, #0x800000000
mov x0, #0x7FFFFFFFF
mov x0, #0x8000000000000000
mov x0, #0x7FFFFFFFFFFFFFFF

x:

adrp x2, x
add x2, x2, :lo12:x

blr x2

movz x2, 19, lsl #16

cmp w2, w3
cset w2, ne
cset x2, ne

tst w2, w3
tst x2, x3, ror #15

sbfx x2, x2, #15, #7
strb w2, [sp, #8]

mul x1, x2, x3

ret

sdiv x1, x2, x3
msub x1, x2, x3, x4
