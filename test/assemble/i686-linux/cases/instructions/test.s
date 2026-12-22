movb %ah, %al
movw %ax, %bp
movl %eax, %ebp
movl %eax, 4(%esp)
movl %eax, 8(%ebp)
movl %eax, 12(%ebp,%ecx,4)
movl %eax, 4(%edx)
movl %eax, 8(%edx)
movl %eax, 12(%edx,%ecx,4)
movl %eax, (%ebp,%ecx,4)
movl %eax, (%ebp,%ecx)
movl %eax, (%esp,%ecx,4)
movl %eax, (%esp,%ecx)
movl %eax, (%edx,%ecx,4)
movl %eax, (%edx,%ecx)
movl 4(%esp), %eax
movl 8(%ebp), %eax
movl 12(%ebp,%ecx,4), %eax
movl (%ebp,%ecx,4), %eax
movl (%ebp,%ecx), %eax
movl $0, %eax
movw $0, %ax
movb $0, %al
movl $1, %eax
movw $1, %ax
movb $1, %al
movb $1, (%eax)
movb $1, 0x30(%eax)
movw $1, (%eax)
movw $1, 0x30(%eax)

a:

subb $1, (%eax)
subb $1, 0x30(%eax)
subw $1, (%eax)
subw $1, 0x30(%eax)

cmpb $1, (%eax)
cmpb $1, 0x30(%eax)
cmpw $1, (%eax)
cmpw $1, 0x30(%eax)

leal (%ebp), %eax
leaw (%ebp), %ax

pushl %eax
pushw %ax
pushl (%eax)
pushw (%eax)
popl %eax
popw %ax
popl (%eax)
popw (%eax)
pushl $0x300
pushw $0x300

calll *(%eax,%ebx)
calll *(%eax)
calll *%eax

jmp a

setne %al
setne (%eax)

movzbw %al, %ax
movzbw (%eax), %ax
movsbw %al, %ax
movsbw (%eax), %ax
movzbl %al, %eax
movzbl (%eax), %eax
movsbl %al, %eax
movsbl (%eax), %eax

movzwl %ax, %eax
movzwl (%eax), %eax
movswl %ax, %eax
movswl (%eax), %eax

mulb %cl
mulw %cx
mull %ecx
imulb %cl
imulw %cx
imull %ecx

imulw %dx, %cx
imulw (%eax), %dx
imull %edx, %ecx
imull (%eax), %edx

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
