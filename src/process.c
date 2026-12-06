#include "process.h"
#include "io.h"
#include "memory.h"
#include "scheduler.h"
#include "serial.h"
#include "string.h"

static pcb_t   proc_table[MAX_PROCS];
static int32_t current_pid = 0;

/* Copy process name safely with null terminator */
static void copy_name(char *dest, const char *src, uint32_t max_len) {
    uint32_t i = 0;
    if (!src) {
        dest[0] = '\0';
        return;
    }
    while (i < max_len - 1 && src[i] != '\0') {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

/* Search process table for a free slot (PID 0 is reserved) */
static int32_t find_unused_slot(void) {
    for (int i = 1; i < MAX_PROCS; i++) {
        if (proc_table[i].state == PROC_UNUSED) {
            return i;
        }
    }
    return -1;
}

/* Entry wrapper so returning from a process triggers clean exit */
static void process_wrapper(void) {
    proc_release_old_stacks();

    pcb_t *cur = proc_get_current();
    __asm__ volatile ("sti");

    if (cur && cur->entry) {
        cur->entry();
    }

    proc_exit();
}

/* Reset all PCB slots and set PID 0 as null_shell */
void proc_init(void) {
    for (int i = 0; i < MAX_PROCS; i++) {
        proc_table[i].pid = i;
        proc_table[i].name[0] = '\0';
        proc_table[i].state = PROC_UNUSED;
        proc_table[i].esp = NULL;
        proc_table[i].stack_base = NULL;
        proc_table[i].stack_size = 0;
        proc_table[i].entry = NULL;
        proc_table[i].cpu_ticks = 0;
    }

    proc_table[0].pid = 0;
    copy_name(proc_table[0].name, "null_shell", MAX_NAME_LEN);
    proc_set_state(0, PROC_CURRENT);
    current_pid = 0;
}

/* Create a new READY process and prepare its starting stack frame */
int32_t proc_create(const char *name, proc_entry_t entry) {
    if (!entry) {
        return -1;
    }

    uint32_t flags = irq_save();

    int32_t slot = find_unused_slot();
    if (slot == -1) {
        proc_clean_terminated();
        slot = find_unused_slot();
    }
    if (slot == -1) {
        irq_restore(flags);
        return -1;
    }

    void *stack = mem_alloc_stack(DEFAULT_STACK_SIZE);
    if (!stack) {
        irq_restore(flags);
        return -1;
    }

    pcb_t *p = &proc_table[slot];
    p->pid = slot;
    copy_name(p->name, name, MAX_NAME_LEN);
    p->entry = entry;
    p->stack_base = stack;
    p->stack_size = DEFAULT_STACK_SIZE;
    p->cpu_ticks = 0;

    /* Push initial registers to match switch_context pop order */
    uint32_t *sp = (uint32_t*)((uint8_t*)stack + DEFAULT_STACK_SIZE);
    *(--sp) = 0;
    *(--sp) = (uint32_t)process_wrapper;
    *(--sp) = 0x00000202U;
    *(--sp) = 0;
    *(--sp) = 0;
    *(--sp) = 0;
    *(--sp) = 0;
    p->esp = sp;

    proc_set_state(slot, PROC_READY);
    irq_restore(flags);
    return slot;
}

/* Mark a process TERMINATED and free its stack if safe */
int32_t proc_terminate(int32_t pid) {
    if (pid <= 0 || pid >= MAX_PROCS) {
        return -1;
    }

    uint32_t flags = irq_save();
    pcb_t *p = &proc_table[pid];
    if (p->state == PROC_UNUSED || p->state == PROC_TERMINATED) {
        irq_restore(flags);
        return -1;
    }

    proc_set_state(pid, PROC_TERMINATED);

    if (pid == current_pid) {
        /* Let the next process free our stack after context switch */
        sched_yield();
    } else if (p->stack_base) {
        mem_free_stack(p->stack_base);
        p->stack_base = NULL;
    }

    irq_restore(flags);
    return 0;
}

void proc_exit(void) {
    proc_terminate(current_pid);
    for (;;) {
        __asm__ volatile ("hlt");
    }
}

/* Free stacks left behind by terminated processes */
void proc_release_old_stacks(void) {
    uint32_t flags = irq_save();
    for (int i = 1; i < MAX_PROCS; i++) {
        if (i != current_pid &&
            proc_table[i].state == PROC_TERMINATED &&
            proc_table[i].stack_base) {
            mem_free_stack(proc_table[i].stack_base);
            proc_table[i].stack_base = NULL;
        }
    }
    irq_restore(flags);
}

/* Recycle TERMINATED PCB slots back to UNUSED */
void proc_clean_terminated(void) {
    uint32_t flags = irq_save();
    for (int i = 1; i < MAX_PROCS; i++) {
        if (i != current_pid && proc_table[i].state == PROC_TERMINATED) {
            if (proc_table[i].stack_base) {
                mem_free_stack(proc_table[i].stack_base);
                proc_table[i].stack_base = NULL;
            }
            proc_set_state(i, PROC_UNUSED);
        }
    }
    irq_restore(flags);
}

// print number with trailing spaces for table column
static void print_padded_uint(uint32_t val, uint32_t width) {
    uint32_t digits = 1;
    uint32_t tmp = val;
    while (tmp >= 10) { digits++; tmp /= 10; }
    serial_put_uint(val);
    for (uint32_t i = digits; i < width; i++) serial_putc(' ');
}

// check if any user process is ready to run
int proc_has_ready_worker(void) {
    for (int i = 1; i < MAX_PROCS; i++) {
        if (proc_table[i].state == PROC_READY) return 1;
    }
    return 0;
}

// update state of a valid process
void proc_set_state(int32_t pid, proc_state_t new_state) {
    if (pid < 0 || pid >= MAX_PROCS) return;
    proc_table[pid].state = new_state;
}

int32_t proc_get_current_pid(void) { return current_pid; }

void proc_set_current_pid(int32_t pid) {
    if (pid >= 0 && pid < MAX_PROCS) current_pid = pid;
}

pcb_t* proc_get_current(void) { return &proc_table[current_pid]; }

// return PCB pointer if slot is active, else NULL
pcb_t* proc_get_by_pid(int32_t pid) {
    if (pid < 0 || pid >= MAX_PROCS) return NULL;
    if (proc_table[pid].state == PROC_UNUSED) return NULL;
    return &proc_table[pid];
}

proc_state_t proc_get_state(int32_t pid) {
    if (pid < 0 || pid >= MAX_PROCS) return PROC_UNUSED;
    return proc_table[pid].state;
}

// convert state enum to readable string
const char* proc_state_name(proc_state_t state) {
    switch (state) {
        case PROC_UNUSED:     return "UNUSED";
        case PROC_READY:      return "READY";
        case PROC_CURRENT:    return "CURRENT";
        case PROC_TERMINATED: return "TERMINATED";
        default:              return "UNKNOWN";
    }
}

// count active and terminated processes
uint32_t proc_get_count(void) {
    uint32_t cnt = 0;
    for (int i = 0; i < MAX_PROCS; i++) {
        if (proc_table[i].state != PROC_UNUSED) cnt++;
    }
    return cnt;
}

// print process table for ps command
void proc_print_table(void) {
    serial_puts("PID | Name             | State      | CPU Ticks\n");
    serial_puts("----+------------------+------------+----------\n");
    for (int i = 0; i < MAX_PROCS; i++) {
        pcb_t *cur = &proc_table[i];
        if (cur->state == PROC_UNUSED) continue;

        print_padded_uint((uint32_t)cur->pid, 3);
        serial_puts(" | ");

        serial_puts(cur->name);
        for (size_t s = strlen(cur->name); s < 16; s++) serial_putc(' ');
        serial_puts(" | ");

        const char *st = proc_state_name(cur->state);
        serial_puts(st);
        for (size_t s = strlen(st); s < 10; s++) serial_putc(' ');
        serial_puts(" | ");

        serial_put_uint(cur->cpu_ticks);
        serial_puts("\n");
    }
}
