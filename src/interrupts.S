.section .text
.global irq0_stub
.global isr_default_stub
.extern timer_irq_handler

irq0_stub:
    pusha
    cld
    call timer_irq_handler
    popa
    iret

isr_default_stub:
    iret
