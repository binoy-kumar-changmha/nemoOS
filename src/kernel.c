#include "types.h"
#include "serial.h"
#include "string.h"
#include "memory.h"
#include "process.h"
#include "scheduler.h"
#include "idt.h"

#define MAX_INPUT 128

static int starts_with(const char* text, const char* prefix) {
    while (*prefix) {
        if (*text++ != *prefix++) {
            return 0;
        }
    }
    return 1;
}

static uint32_t parse_uint(const char* text) {
    uint32_t value = 0;
    while (*text == ' ') text++;
    while (*text >= '0' && *text <= '9') {
        value = value * 10U + (uint32_t)(*text - '0');
        text++;
    }
    return value;
}

static void busy_wait_ticks(uint32_t ticks) {
    uint32_t start_tick = sched_get_ticks();
    while ((sched_get_ticks() - start_tick) < ticks) {
        __asm__ volatile ("pause");
    }
}

static void run_rr_worker(char label) {
    uint8_t* buffer = (uint8_t*)kmalloc(64);
    if (buffer != NULL) {
        buffer[0] = (uint8_t)label;
    }

    for (int step = 1; step <= 3; step++) {
        serial_puts("[Worker ");
        serial_putc(label);
        serial_puts("] step ");
        serial_put_uint((uint32_t)step);
        serial_puts("\n");
        proc_sleep(20);
    }

    if (buffer != NULL) {
        kfree(buffer);
    }
    serial_puts("[Worker ");
    serial_putc(label);
    serial_puts("] finished!\n");
}

static void worker_a(void) { run_rr_worker('A'); }
static void worker_b(void) { run_rr_worker('B'); }
static void worker_c(void) { run_rr_worker('C'); }

static int32_t ipc_receiver_pid = -1;

static void ipc_receiver_proc(void) {
    serial_puts("[IPC Receiver] waiting for 2 messages...\n");
    for (int i = 0; i < 2; i++) {
        uint32_t msg = ipc_receive();
        serial_puts("[IPC Receiver] got message: ");
        serial_put_uint(msg);
        serial_puts("\n");
    }
    serial_puts("[IPC Receiver] done!\n");
}

static void ipc_sender_proc(void) {
    proc_sleep(10);
    serial_puts("[IPC Sender] sending 101...\n");
    ipc_send(ipc_receiver_pid, 101);
    proc_sleep(10);
    serial_puts("[IPC Sender] sending 202...\n");
    ipc_send(ipc_receiver_pid, 202);
    serial_puts("[IPC Sender] done!\n");
}

static void aging_high_proc(void) {
    for (int step = 1; step <= 6; step++) {
        serial_puts("[High Prio] CPU step ");
        serial_put_uint((uint32_t)step);
        serial_puts(" (tick ");
        serial_put_uint(sched_get_ticks());
        serial_puts(")\n");
        busy_wait_ticks(15);
    }
    serial_puts("[High Prio] finished!\n");
}

static void aging_low_proc(void) {
    pcb_t* current = proc_get_current();
    serial_puts("[Low Prio] got CPU at tick ");
    serial_put_uint(sched_get_ticks());
    serial_puts(" (age boosts: ");
    serial_put_uint(current->age_boosts);
    serial_puts(")\n");
}

static void bg_worker_proc(void) {
    int32_t pid = proc_get_current_pid();
    for (int i = 1; i <= 20; i++) {
        serial_puts("[BG PID ");
        serial_put_uint((uint32_t)pid);
        serial_puts("] heartbeat ");
        serial_put_uint((uint32_t)i);
        serial_puts("\n");
        proc_sleep(50);
    }
}

static void cmd_help(void) {
    serial_puts("Available commands:\n");
    serial_puts("  help          - Show this help menu\n");
    serial_puts("  ps            - Show process table\n");
    serial_puts("  mem           - Show memory manager stats\n");
    serial_puts("  memtest       - Test heap coalescing and stack pool\n");
    serial_puts("  demo_rr       - Run Round-Robin multitasking demo\n");
    serial_puts("  demo_ipc      - Run IPC send/receive demo\n");
    serial_puts("  demo_aging    - Run CPU-bound Priority + Aging demo\n");
    serial_puts("  spawn         - Spawn a background worker (test ps/kill)\n");
    serial_puts("  kill <pid>    - Terminate a process by PID\n");
    serial_puts("  clean         - Reclaim TERMINATED slots back to UNUSED\n");
    serial_puts("  quantum <n>   - Set time quantum in ticks (current: ");
    serial_put_uint(sched_get_quantum());
    serial_puts(")\n");
    serial_puts("  aging <on|off>- Toggle priority aging (current: ");
    serial_puts(sched_get_aging() ? "on" : "off");
    serial_puts(")\n");
    serial_puts("  ticks         - Show system timer ticks\n");
}

static void cmd_memtest(void) {
    serial_puts("Running Memory Manager test...\n");

    void* first  = kmalloc(128);
    void* second = kmalloc(256);
    void* third  = kmalloc(64);
    serial_puts("Allocated 3 heap blocks (128, 256, 64 bytes)\n");

    void* stack1 = mem_alloc_stack(DEFAULT_STACK_SIZE);
    void* stack2 = mem_alloc_stack(DEFAULT_STACK_SIZE);
    serial_puts("Allocated 2 extra 4KB stack slots\n");
    mem_print_stats();

    kfree(first);
    kfree(second);
    kfree(third);
    mem_free_stack(stack1);
    mem_free_stack(stack2);
    serial_puts("Freed all test heap blocks and stack slots:\n");
    mem_print_stats();
}

static void handle_command(const char* command) {
    if (strcmp(command, "help") == 0) {
        cmd_help();
    } else if (strcmp(command, "ps") == 0) {
        proc_print_table();
    } else if (strcmp(command, "mem") == 0) {
        mem_print_stats();
    } else if (strcmp(command, "memtest") == 0) {
        cmd_memtest();
    } else if (strcmp(command, "demo_rr") == 0) {
        proc_create("worker_a", worker_a, 5);
        proc_create("worker_b", worker_b, 5);
        proc_create("worker_c", worker_c, 5);
        serial_puts("Spawned 3 Round-Robin worker processes.\n");
    } else if (strcmp(command, "demo_ipc") == 0) {
        ipc_receiver_pid = proc_create("ipc_recv", ipc_receiver_proc, 6);
        proc_create("ipc_send", ipc_sender_proc, 5);
        serial_puts("Spawned IPC receiver & sender.\n");
    } else if (strcmp(command, "demo_aging") == 0) {
        proc_create("high_prio", aging_high_proc, 6);
        proc_create("low_prio", aging_low_proc, 2);
        serial_puts("Spawned CPU-bound high (6) and low (2) priority processes.\n");
    } else if (strcmp(command, "spawn") == 0) {
        int32_t pid = proc_create("bg_worker", bg_worker_proc, 4);
        if (pid > 0) {
            serial_puts("Spawned bg_worker with PID ");
            serial_put_uint((uint32_t)pid);
            serial_puts("\n");
        } else {
            serial_puts("Failed to spawn worker (table or stack pool full).\n");
        }
    } else if (starts_with(command, "kill ")) {
        uint32_t pid = parse_uint(command + 5);
        if (proc_terminate((int32_t)pid) == 0) {
            serial_puts("Terminated PID ");
            serial_put_uint(pid);
            serial_puts("\n");
        } else {
            serial_puts("Cannot terminate PID ");
            serial_put_uint(pid);
            serial_puts("\n");
        }
    } else if (strcmp(command, "clean") == 0) {
        proc_clean_terminated();
        serial_puts("Cleaned terminated process slots.\n");
    } else if (starts_with(command, "quantum ")) {
        uint32_t new_quantum = parse_uint(command + 8);
        if (new_quantum > 0) {
            sched_set_quantum(new_quantum);
            serial_puts("Time quantum set to ");
            serial_put_uint(new_quantum);
            serial_puts(" ticks.\n");
        } else {
            serial_puts("Usage: quantum <positive_number>\n");
        }
    } else if (strcmp(command, "aging on") == 0) {
        sched_set_aging(1);
        serial_puts("Priority aging enabled.\n");
    } else if (strcmp(command, "aging off") == 0) {
        sched_set_aging(0);
        serial_puts("Priority aging disabled.\n");
    } else if (strcmp(command, "ticks") == 0) {
        serial_puts("System ticks: ");
        serial_put_uint(sched_get_ticks());
        serial_puts("\n");
    } else {
        serial_puts("Unknown command: ");
        serial_puts(command);
        serial_puts(" (type 'help')\n");
    }
}

void kmain(void) {
    char input[MAX_INPUT];
    int length = 0;

    serial_init();
    mem_init();
    proc_init();
    sched_init();
    idt_timer_init(100);

    __asm__ volatile ("sti");

    serial_puts("\n========================================\n");
    serial_puts("    kacchiOS - CSE 3202 Lab Project\n");
    serial_puts("========================================\n");
    serial_puts("Memory Manager, Process Manager, Scheduler ready.\n");
    serial_puts("Type 'help' for available commands.\n\n");

    while (1) {
        serial_puts("kacchiOS> ");
        length = 0;

        while (1) {
            char ch;
            if (!serial_try_getc(&ch)) {
                sched_yield();
                __asm__ volatile ("hlt");
                continue;
            }

            if (ch == '\r' || ch == '\n') {
                input[length] = '\0';
                serial_puts("\n");
                break;
            } else if ((ch == '\b' || ch == 0x7F) && length > 0) {
                length--;
                serial_puts("\b \b");
            } else if (ch >= 32 && ch < 127 && length < MAX_INPUT - 1) {
                input[length++] = ch;
                serial_putc(ch);
            }
        }

        if (length > 0) {
            handle_command(input);
        }
    }
}
