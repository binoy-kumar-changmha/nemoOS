#ifndef IO_H
#define IO_H

#include "types.h"

/* Write 1 byte to x86 I/O port */
static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

/* Read 1 byte from x86 I/O port */
static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

/* Save EFLAGS and clear IF (disable interrupts) */
static inline uint32_t irq_save(void) {
    uint32_t saved_flags;
    __asm__ volatile ("pushfl; popl %0; cli" : "=r"(saved_flags) : : "memory");
    return saved_flags;
}

/* Restore previously saved EFLAGS */
static inline void irq_restore(uint32_t saved_flags) {
    __asm__ volatile ("pushl %0; popfl" : : "r"(saved_flags) : "memory", "cc");
}

#endif
