#include "process.h"
#include "io.h"
#include "memory.h"
#include "scheduler.h"
#include "serial.h"
#include "string.h"

// ---- process table ----

static pcb_t   proc_table[MAX_PROCS];
static int32_t current_pid = 0;

// ---- small helpers ----

static void copy_name(char* dest, const char* src, uint32_t max_len) {
    uint32_t i = 0;
    if (src == NULL) {
        dest[0] = '\0';
        return;
    }
    while (i < max_len - 1 && src[i] != '\0') {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

static void print_padded_uint(uint32_t value, uint32_t width) {
    uint32_t digits = 1;
    uint32_t temp = value;
    while (temp >= 10) {
        digits++;
        temp /= 10;
    }
    serial_put_uint(value);
    for (uint32_t i = digits; i < width; i++) {
        serial_putc(' ');
    }
}

static int32_t find_unused_slot(void) {
    for (int i = 1; i < MAX_PROCS; i++) {
        if (proc_table[i].state == PROC_UNUSED) {
            return i;
        }
    }
    return -1;
}

// ---- startup wrapper for new processes ----

static void process_wrapper(void) {
    proc_release_old_stacks();

    pcb_t* current = proc_get_current();
    __asm__ volatile ("sti");

    if (current != NULL && current->entry != NULL) {
        current->entry();
    }

    // exit automatically when the process function ends
    proc_exit();
}

// ---- process table init and creation ----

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

    // PID 0 is always the shell process
    proc_table[0].pid = 0;
    copy_name(proc_table[0].name, "null_shell", MAX_NAME_LEN);
    proc_set_state(0, PROC_CURRENT);
    current_pid = 0;
}

int32_t proc_create(const char* name, proc_entry_t entry) {
    if (entry == NULL) {
        return -1;
    }

    uint32_t saved_flags = irq_save();

    // find an empty slot, or clear old finished ones if table is full
    int32_t slot = find_unused_slot();
    if (slot == -1) {
        proc_clean_terminated();
        slot = find_unused_slot();
    }
    if (slot == -1) {
        irq_restore(saved_flags);
        return -1;
    }

    void* stack = mem_alloc_stack(DEFAULT_STACK_SIZE);
    if (stack == NULL) {
        irq_restore(saved_flags);
        return -1;
    }

    pcb_t* proc = &proc_table[slot];
    proc->pid = slot;
    copy_name(proc->name, name, MAX_NAME_LEN);
    proc->entry = entry;
    proc->stack_base = stack;
    proc->stack_size = DEFAULT_STACK_SIZE;
    proc->cpu_ticks = 0;

    // set up starting stack values for switch_context
    uint32_t* stack_ptr = (uint32_t*)((uint8_t*)stack + DEFAULT_STACK_SIZE);
    *(--stack_ptr) = 0;
    *(--stack_ptr) = (uint32_t)process_wrapper; // return address
    *(--stack_ptr) = 0x00000202U;               // EFLAGS with interrupts on
    *(--stack_ptr) = 0;                         // EBP
    *(--stack_ptr) = 0;                         // EBX
    *(--stack_ptr) = 0;                         // ESI
    *(--stack_ptr) = 0;                         // EDI
    proc->esp = stack_ptr;

    proc_set_state(slot, PROC_READY);
    irq_restore(saved_flags);
    return slot;
}

// ---- state transition and termination ----

void proc_set_state(int32_t pid, proc_state_t new_state) {
    if (pid < 0 || pid >= MAX_PROCS) {
        return;
    }
    proc_table[pid].state = new_state;
}

int32_t proc_terminate(int32_t pid) {
    // do not allow killing PID 0 (shell)
    if (pid <= 0 || pid >= MAX_PROCS) {
        return -1;
    }

    uint32_t saved_flags = irq_save();
    pcb_t* proc = &proc_table[pid];
    if (proc->state == PROC_UNUSED || proc->state == PROC_TERMINATED) {
        irq_restore(saved_flags);
        return -1;
    }

    proc_set_state(pid, PROC_TERMINATED);

    if (pid == current_pid) {
        // cannot free our own stack while still using it
        sched_yield();
    } else if (proc->stack_base != NULL) {
        mem_free_stack(proc->stack_base);
        proc->stack_base = NULL;
    }

    irq_restore(saved_flags);
    return 0;
}

void proc_exit(void) {
    proc_terminate(current_pid);
    for (;;) {
        __asm__ volatile ("hlt");
    }
}

// ---- stack cleanup ----

void proc_release_old_stacks(void) {
    uint32_t saved_flags = irq_save();
    for (int i = 1; i < MAX_PROCS; i++) {
        if (i != current_pid &&
            proc_table[i].state == PROC_TERMINATED &&
            proc_table[i].stack_base != NULL) {
            mem_free_stack(proc_table[i].stack_base);
            proc_table[i].stack_base = NULL;
        }
    }
    irq_restore(saved_flags);
}

void proc_clean_terminated(void) {
    uint32_t saved_flags = irq_save();
    for (int i = 1; i < MAX_PROCS; i++) {
        if (i != current_pid && proc_table[i].state == PROC_TERMINATED) {
            if (proc_table[i].stack_base != NULL) {
                mem_free_stack(proc_table[i].stack_base);
                proc_table[i].stack_base = NULL;
            }
            proc_set_state(i, PROC_UNUSED);
        }
    }
    irq_restore(saved_flags);
}

int proc_has_ready_worker(void) {
    for (int i = 1; i < MAX_PROCS; i++) {
        if (proc_table[i].state == PROC_READY) {
            return 1;
        }
    }
    return 0;
}

// ---- utility getters and table printer ----

int32_t proc_get_current_pid(void) {
    return current_pid;
}

void proc_set_current_pid(int32_t pid) {
    if (pid >= 0 && pid < MAX_PROCS) {
        current_pid = pid;
    }
}

pcb_t* proc_get_current(void) {
    return &proc_table[current_pid];
}

pcb_t* proc_get_by_pid(int32_t pid) {
    if (pid < 0 || pid >= MAX_PROCS) {
        return NULL;
    }
    if (proc_table[pid].state == PROC_UNUSED) {
        return NULL;
    }
    return &proc_table[pid];
}

proc_state_t proc_get_state(int32_t pid) {
    if (pid < 0 || pid >= MAX_PROCS) {
        return PROC_UNUSED;
    }
    return proc_table[pid].state;
}

const char* proc_state_name(proc_state_t state) {
    switch (state) {
        case PROC_UNUSED:     return "UNUSED";
        case PROC_READY:      return "READY";
        case PROC_CURRENT:    return "CURRENT";
        case PROC_TERMINATED: return "TERMINATED";
        default:              return "UNKNOWN";
    }
}

uint32_t proc_get_count(void) {
    uint32_t count = 0;
    for (int i = 0; i < MAX_PROCS; i++) {
        if (proc_table[i].state != PROC_UNUSED) {
            count++;
        }
    }
    return count;
}

void proc_print_table(void) {
    serial_puts("PID | Name             | State      | CPU Ticks\n");
    serial_puts("----+------------------+------------+----------\n");
    for (int i = 0; i < MAX_PROCS; i++) {
        pcb_t* proc = &proc_table[i];
        if (proc->state == PROC_UNUSED) {
            continue;
        }
        print_padded_uint((uint32_t)proc->pid, 3);
        serial_puts(" | ");

        serial_puts(proc->name);
        for (size_t s = strlen(proc->name); s < 16; s++) {
            serial_putc(' ');
        }
        serial_puts(" | ");

        const char* state_text = proc_state_name(proc->state);
        serial_puts(state_text);
        for (size_t s = strlen(state_text); s < 10; s++) {
            serial_putc(' ');
        }
        serial_puts(" | ");
        serial_put_uint(proc->cpu_ticks);
        serial_puts("\n");
    }
}
