movb %ah, %al
movb %bpl, %al
movb %r15b, %r14b
movw %ax, %bp
movl %eax, %ebp
movq %rax, %rbp
movq %rax, %rsp
movq %rax, 4(%rsp)
movq %rax, 8(%rbp)
movq %rax, 12(%rbp,%rcx,4)
movq %rax, 4(%rdx)
movq %rax, 8(%rdx)
movq %rax, 12(%rdx,%rcx,4)
movq %rax, (%rbp,%rcx,4)
movq %rax, (%rbp,%rcx)
movq %rax, (%rsp,%rcx,4)
movq %rax, (%rsp,%rcx)
movq %rax, (%rdx,%rcx,4)
movq %rax, (%rdx,%rcx)
movq 4(%rsp), %rax
movq 8(%rbp), %rax
movq 12(%rbp,%rcx,4), %rax
movq (%rbp,%rcx,4), %rax
movq (%rbp,%rcx), %rax
movq $0, %rax
movl $0, %eax
movw $0, %ax
movb $0, %al
movq $1, %rax
movl $1, %eax
movw $1, %ax
movb $1, %al
movb $1, (%rax)
movb $1, 0x30(%rax)
movw $1, (%rax)
movw $1, 0x30(%rax)

movq $0xf0000000000, %rax
movabsq $a, %rax
a:

subb $1, (%rax)
subb $1, 0x30(%rax)
subw $1, (%rax)
subw $1, 0x30(%rax)

cmpb $1, (%rax)
cmpb $1, 0x30(%rax)
cmpw $1, (%rax)
cmpw $1, 0x30(%rax)

leaq (%rbp), %rax
leaq (%ebp), %rax
leal (%rbp), %eax
leal (%ebp), %eax
leaw (%rbp), %ax
leaw (%ebp), %ax

pushq %rax
pushw %ax
pushq (%rax)
pushw (%rax)
pushq $0x300
pushw $0x300

movaps %xmm0, %xmm1
movaps (%rbp), %xmm1
movaps %xmm15, (%rbp)

callq *(%rax,%rbx)
callq *(%rax)
callq *%rax

jmp a

setne %al
setne (%rax)
