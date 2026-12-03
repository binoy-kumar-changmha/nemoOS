.section .text
.global switch_context

/* void switch_context(uint32_t** old_esp, uint32_t* new_esp) */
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
