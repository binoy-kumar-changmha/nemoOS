UNAME_S := $(shell uname -s)

ifeq ($(UNAME_S),Darwin)
CC      = i686-elf-gcc
LD      = i686-elf-ld
AS      = i686-elf-as
CFLAGS  = -ffreestanding -O2 -Wall -Wextra -nostdinc -fno-builtin -fno-stack-protector -I.
ASFLAGS =
LDFLAGS =
else
CC      = gcc
LD      = ld
AS      = as
CFLAGS  = -m32 -ffreestanding -O2 -Wall -Wextra -nostdinc -fno-builtin -fno-stack-protector -fno-pie -I.
ASFLAGS = --32
LDFLAGS = -m elf_i386
endif

OBJS = boot.o context_switch.o interrupts.o kernel.o serial.o string.o \
       memory.o process.o scheduler.o idt.o

all: kernel.elf

kernel.elf: $(OBJS)
	$(LD) $(LDFLAGS) -T link.ld -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(AS) $(ASFLAGS) $< -o $@

run: kernel.elf
	qemu-system-i386 -kernel kernel.elf -m 64M -serial stdio -display none

run-vga: kernel.elf
	qemu-system-i386 -kernel kernel.elf -m 64M -serial mon:stdio

debug: kernel.elf
	qemu-system-i386 -kernel kernel.elf -m 64M -serial stdio -display none -s -S &
	@echo "GDB server listening on port 1234"

clean:
	rm -f *.o kernel.elf

.PHONY: all run run-vga debug clean
