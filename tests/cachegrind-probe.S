    .text
    .globl _start
_start:
    xor %edi, %edi
#if defined(CROSS_LINE)
    movzwl data+63(%rip), %edi
#elif defined(MODIFY)
    incb data(%rip)
#elif defined(SHARED_LL)
    addb data(%rip), %dil
    addb data+128(%rip), %dil
    jmp next_code_line
    .balign 512
next_code_line:
    addb data(%rip), %dil
#else
    addb data(%rip), %dil
    movb $0, data+128(%rip)
    addb data(%rip), %dil
    addb data+64(%rip), %dil
    addb data+128(%rip), %dil
    addb data+64(%rip), %dil
#endif
    mov $60, %eax
    syscall

    .bss
    .balign 4096
data:
    .zero 256

    .section .note.GNU-stack,"",@progbits
