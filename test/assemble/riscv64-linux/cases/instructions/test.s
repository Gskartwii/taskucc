sd s0, 8(t2)
sd s0, (t2)
sw s0, 8(t2)
sw s0, (t2)
ld s0, 8(t2)
ld s0, (t2)
lw s0, 8(t2)
lw s0, (t2)
addi s0, t2, 3
addi s0, t2, -3
li s0, 8
li s0, -8
li s0, -4096
li s0, -4095
li s0, 4095
li s0, 4096
li s0, 0x80000000
li s0, 0x7fffffff
li s0, -0x80000000
li s0, 0x800000000000
li s0, 0x7fffffffffffffff
li s0, 0x8000000000000000

x:

lui s0, %hi(x)
la s0, x

jalr s0
jalr s0, (t2)
jalr s0, 8(t2)

snez s0, t2

beq s0, t2, x
ret
