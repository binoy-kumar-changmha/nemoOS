#include "idt.h"
#include "io.h"
#include "scheduler.h"

#define IDT_SIZE    256
#define PIC1_CMD    0x20
#define PIC1_DATA   0x21
#define PIC2_CMD    0xA0
#define PIC2_DATA   0xA1
#define PIT_CH0     0x40
#define PIT_CMD     0x43
#define PIT_BASE_HZ 1193180U

typedef struct {
    uint16_t base_low;
    uint16_t selector;
    uint8_t  zero;
    uint8_t  flags;
    uint16_t base_high;
} __attribute__((packed)) idt_entry_t;

typedef struct {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed)) idt_ptr_t;

static idt_entry_t idt[IDT_SIZE];
static idt_ptr_t   idt_descriptor;

extern void irq0_stub(void);
extern void isr_default_stub(void);

static void idt_set_gate(uint8_t vector, uint32_t handler, uint16_t selector, uint8_t flags) {
    idt[vector].base_low  = (uint16_t)(handler & 0xFFFFU);
    idt[vector].selector  = selector;
    idt[vector].zero      = 0;
    idt[vector].flags     = flags;
    idt[vector].base_high = (uint16_t)((handler >> 16) & 0xFFFFU);
}

static void pic_remap(void) {
    outb(PIC1_CMD, 0x11);
    outb(PIC2_CMD, 0x11);
    outb(PIC1_DATA, 0x20);
    outb(PIC2_DATA, 0x28);
    outb(PIC1_DATA, 0x04);
    outb(PIC2_DATA, 0x02);
    outb(PIC1_DATA, 0x01);
    outb(PIC2_DATA, 0x01);

    /* Unmask only IRQ0 (timer) */
    outb(PIC1_DATA, 0xFE);
    outb(PIC2_DATA, 0xFF);
}

void idt_timer_init(uint32_t frequency_hz) {
    uint16_t code_seg;
    __asm__ volatile ("mov %%cs, %0" : "=r"(code_seg));

    for (int i = 0; i < IDT_SIZE; i++) {
        idt_set_gate((uint8_t)i, (uint32_t)isr_default_stub, code_seg, 0x8E);
    }

    pic_remap();
    idt_set_gate(32, (uint32_t)irq0_stub, code_seg, 0x8E);

    idt_descriptor.limit = (uint16_t)(sizeof(idt) - 1);
    idt_descriptor.base  = (uint32_t)&idt;
    __asm__ volatile ("lidt %0" : : "m"(idt_descriptor));

    if (frequency_hz == 0) {
        frequency_hz = 100;
    }
    uint32_t divisor = PIT_BASE_HZ / frequency_hz;
    outb(PIT_CMD, 0x36);
    outb(PIT_CH0, (uint8_t)(divisor & 0xFFU));
    outb(PIT_CH0, (uint8_t)((divisor >> 8) & 0xFFU));
}

void timer_irq_handler(void) {
    /* Send EOI before switching stacks so timer keeps ticking */
    outb(PIC1_CMD, 0x20);
    sched_on_tick();
}
