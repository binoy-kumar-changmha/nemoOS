#ifndef SERIAL_H
#define SERIAL_H

#include "types.h"

void serial_init(void);

// output helpers
void serial_putc(char ch);
void serial_puts(const char* text);
void serial_put_uint(uint32_t number);

// input helpers
char serial_getc(void);
int  serial_try_getc(char* out_char);

#endif
