.section .text
.global switch_context

/* save old registers, swap stack pointer, load new registers */
switch_context:
    mov 4(%esp), %eax
    mov 8(%esp), %edx

    pushfl
    push %ebp
    push %ebx
    push %esi
    push %edi

    mov %esp, (%eax)
    mov %edx, %esp

    pop %edi
    pop %esi
    pop %ebx
    pop %ebp
    popfl
    ret
