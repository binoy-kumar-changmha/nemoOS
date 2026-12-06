.section .text
.global irq0_stub
.global isr_default_stub
.extern timer_irq_handler

/* timer interrupt entry: save registers, run handler, restore registers */
irq0_stub:
    pusha
    cld
    call timer_irq_handler
    popa
    iret

/* default empty handler for unused interrupts */
isr_default_stub:
    iret
