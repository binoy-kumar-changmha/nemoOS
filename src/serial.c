#include "serial.h"
#include "io.h"

#define COM1_PORT 0x3F8

// ---- serial port setup ----

void serial_init(void) {
    outb(COM1_PORT + 1, 0x00); // turn off serial interrupts
    outb(COM1_PORT + 3, 0x80); // enable baud rate divisor mode
    outb(COM1_PORT + 0, 0x03); // set 38400 baud (low byte)
    outb(COM1_PORT + 1, 0x00); // set 38400 baud (high byte)
    outb(COM1_PORT + 3, 0x03); // 8 data bits, no parity, 1 stop bit
    outb(COM1_PORT + 2, 0xC7); // enable FIFO buffer
    outb(COM1_PORT + 4, 0x0B); // turn on ready signals
}

// ---- writing characters and numbers ----

static int tx_ready(void) {
    // wait until port is ready to send
    return inb(COM1_PORT + 5) & 0x20;
}

static void write_char_raw(char ch) {
    if (ch == '\n') {
        write_char_raw('\r');
    }
    while (!tx_ready());
    outb(COM1_PORT, (uint8_t)ch);
}

void serial_putc(char ch) {
    uint32_t saved_flags = irq_save();
    write_char_raw(ch);
    irq_restore(saved_flags);
}

void serial_puts(const char* text) {
    // turn off interrupts so two processes do not mix text
    uint32_t saved_flags = irq_save();
    while (*text) {
        write_char_raw(*text++);
    }
    irq_restore(saved_flags);
}

void serial_put_uint(uint32_t number) {
    char digits[12];
    int index = 0;

    if (number == 0) {
        serial_putc('0');
        return;
    }

    while (number > 0) {
        digits[index++] = (char)('0' + (number % 10));
        number /= 10;
    }

    uint32_t saved_flags = irq_save();
    while (index > 0) {
        write_char_raw(digits[--index]);
    }
    irq_restore(saved_flags);
}

// ---- reading characters ----

static int rx_ready(void) {
    return inb(COM1_PORT + 5) & 0x01;
}

char serial_getc(void) {
    while (!rx_ready());
    return (char)inb(COM1_PORT);
}

int serial_try_getc(char* out_char) {
    if (!rx_ready()) {
        return 0;
    }
    *out_char = (char)inb(COM1_PORT);
    return 1;
}
