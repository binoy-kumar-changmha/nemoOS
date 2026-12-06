.section .text
.global switch_context

/* 32-bit x86 context switch (2203172 - Sifat)
 * void switch_context(uint32_t** old_esp, uint32_t* new_esp)
 */
switch_context:
    mov 4(%esp), %eax       /* &old_proc->esp */
    mov 8(%esp), %edx       /* next_proc->esp */

    pushfl
    push %ebp
    push %ebx
    push %esi
    push %edi

    mov %esp, (%eax)        /* save current stack pointer */
    mov %edx, %esp          /* switch to new stack */

    pop %edi
    pop %esi
    pop %ebx
    pop %ebp
    popfl
    ret
