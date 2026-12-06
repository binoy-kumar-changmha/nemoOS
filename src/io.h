#ifndef IO_H
#define IO_H

#include "types.h"

// write one byte to a hardware port
static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

// read one byte from a hardware port
static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

// save current interrupt flag and disable interrupts
static inline uint32_t irq_save(void) {
    uint32_t saved_flags;
    __asm__ volatile ("pushfl; popl %0; cli" : "=r"(saved_flags) : : "memory");
    return saved_flags;
}

// restore saved interrupt flag
static inline void irq_restore(uint32_t saved_flags) {
    __asm__ volatile ("pushl %0; popfl" : : "r"(saved_flags) : "memory", "cc");
}

#endif
