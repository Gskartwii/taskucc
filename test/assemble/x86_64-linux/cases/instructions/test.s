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

movl $1, %r8d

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
popq %rax
popw %ax
popq (%rax)
popw (%rax)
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

movzbw %al, %ax
movzbw (%rax), %ax
movsbw %al, %ax
movsbw (%rax), %ax
movzbl %al, %eax
movzbl (%rax), %eax
movsbl %al, %eax
movsbl (%rax), %eax
movzbq %al, %rax
movzbq (%rax), %rax
movsbq %al, %rax
movsbq (%rax), %rax

movzwl %ax, %eax
movzwl (%rax), %eax
movswl %ax, %eax
movswl (%rax), %eax
movzwq %ax, %rax
movzwq (%rax), %rax
movswq %ax, %rax
movswq (%rax), %rax

movslq %eax, %rax
movslq (%rax), %rax

mulb %cl
mulw %cx
mull %ecx
mulq %rcx
imulb %cl
imulw %cx
imull %ecx
imulq %rcx

imulw %dx, %cx
imulw (%rax), %dx
imull %edx, %ecx
imull (%rax), %edx
imulq %rdx, %rcx
imulq (%rax), %rdx

shlb %cl, %al
shrb %cl, %al
sarb %cl, %al
salb %cl, %al
shlw %cl, %ax
shrw %cl, %ax
sarw %cl, %ax
salw %cl, %ax
shll %cl, %eax
shrl %cl, %eax
sarl %cl, %eax
sall %cl, %eax
shlq %cl, %rax
shrq %cl, %rax
sarq %cl, %rax
salq %cl, %rax

shlb $2, %al
shrb $2, %al
sarb $2, %al
salb $2, %al
shlw $2, %ax
shrw $2, %ax
sarw $2, %ax
salw $2, %ax
shll $2, %eax
shrl $2, %eax
sarl $2, %eax
sall $2, %eax
shlq $2, %rax
shrq $2, %rax
sarq $2, %rax
salq $2, %rax
