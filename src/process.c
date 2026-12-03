#include "process.h"
#include "io.h"
#include "memory.h"
#include "scheduler.h"
#include "serial.h"
#include "string.h"

static pcb_t   proc_table[MAX_PROCS];
static int32_t current_pid = 0;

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

static void process_wrapper(void) {
    proc_release_old_stacks();

    pcb_t* current = proc_get_current();
    __asm__ volatile ("sti");

    if (current != NULL && current->entry != NULL) {
        current->entry();
    }

    proc_exit();
}

void proc_init(void) {
    for (int i = 0; i < MAX_PROCS; i++) {
        proc_table[i].pid = i;
        proc_table[i].name[0] = '\0';
        proc_table[i].state = PROC_UNUSED;
        proc_table[i].esp = NULL;
        proc_table[i].stack_base = NULL;
        proc_table[i].stack_size = 0;
        proc_table[i].entry = NULL;
        proc_table[i].base_priority = MIN_PRIORITY;
        proc_table[i].current_priority = MIN_PRIORITY;
        proc_table[i].wait_ticks = 0;
        proc_table[i].age_boosts = 0;
        proc_table[i].cpu_ticks = 0;
        proc_table[i].sleep_until = 0;
        proc_table[i].inbox_head = 0;
        proc_table[i].inbox_tail = 0;
        proc_table[i].inbox_count = 0;
    }

    proc_table[0].pid = 0;
    copy_name(proc_table[0].name, "null_shell", MAX_NAME_LEN);
    proc_set_state(0, PROC_CURRENT);
    proc_table[0].base_priority = MIN_PRIORITY;
    proc_table[0].current_priority = MIN_PRIORITY;
    current_pid = 0;
}

static int32_t find_unused_slot(void) {
    for (int i = 1; i < MAX_PROCS; i++) {
        if (proc_table[i].state == PROC_UNUSED) {
            return i;
        }
    }
    return -1;
}

int32_t proc_create(const char* name, proc_entry_t entry, uint32_t priority) {
    if (entry == NULL) {
        return -1;
    }

    if (priority < MIN_PRIORITY) priority = MIN_PRIORITY;
    if (priority > MAX_PRIORITY) priority = MAX_PRIORITY;

    uint32_t saved_flags = irq_save();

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
    proc->base_priority = priority;
    proc->current_priority = priority;
    proc->wait_ticks = 0;
    proc->age_boosts = 0;
    proc->cpu_ticks = 0;
    proc->sleep_until = 0;
    proc->inbox_head = 0;
    proc->inbox_tail = 0;
    proc->inbox_count = 0;

    /* Initial frame matching switch_context: EDI, ESI, EBX, EBP, EFLAGS, EIP */
    uint32_t* stack_ptr = (uint32_t*)((uint8_t*)stack + DEFAULT_STACK_SIZE);
    *(--stack_ptr) = 0;
    *(--stack_ptr) = (uint32_t)process_wrapper;
    *(--stack_ptr) = 0x00000202U;
    *(--stack_ptr) = 0;
    *(--stack_ptr) = 0;
    *(--stack_ptr) = 0;
    *(--stack_ptr) = 0;
    proc->esp = stack_ptr;

    proc_set_state(slot, PROC_READY);
    irq_restore(saved_flags);
    return slot;
}

void proc_set_state(int32_t pid, proc_state_t new_state) {
    if (pid < 0 || pid >= MAX_PROCS) {
        return;
    }
    proc_table[pid].state = new_state;
}

int32_t proc_terminate(int32_t pid) {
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
        /* Switch off our stack first; the next task frees it */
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

void proc_sleep(uint32_t ticks) {
    if (ticks == 0 || current_pid == 0) {
        return;
    }

    uint32_t saved_flags = irq_save();
    pcb_t* current = proc_get_current();
    current->sleep_until = sched_get_ticks() + ticks;
    proc_set_state(current->pid, PROC_SLEEPING);
    sched_yield();
    irq_restore(saved_flags);
}

int32_t ipc_send(int32_t dest_pid, uint32_t message) {
    if (dest_pid < 0 || dest_pid >= MAX_PROCS) {
        return -1;
    }

    uint32_t saved_flags = irq_save();
    pcb_t* receiver = &proc_table[dest_pid];
    if (receiver->state == PROC_UNUSED || receiver->state == PROC_TERMINATED) {
        irq_restore(saved_flags);
        return -1;
    }
    if (receiver->inbox_count >= MAX_MESSAGES) {
        irq_restore(saved_flags);
        return -1;
    }

    receiver->inbox[receiver->inbox_tail] = message;
    receiver->inbox_tail = (receiver->inbox_tail + 1) % MAX_MESSAGES;
    receiver->inbox_count++;

    if (receiver->state == PROC_BLOCKED) {
        proc_set_state(dest_pid, PROC_READY);
    }

    irq_restore(saved_flags);
    return 0;
}

uint32_t ipc_receive(void) {
    uint32_t saved_flags = irq_save();
    pcb_t* current = proc_get_current();

    while (current->inbox_count == 0) {
        proc_set_state(current->pid, PROC_BLOCKED);
        sched_yield();
    }

    uint32_t message = current->inbox[current->inbox_head];
    current->inbox_head = (current->inbox_head + 1) % MAX_MESSAGES;
    current->inbox_count--;

    irq_restore(saved_flags);
    return message;
}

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
        case PROC_BLOCKED:    return "BLOCKED";
        case PROC_SLEEPING:   return "SLEEPING";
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
    serial_puts("PID | Name             | State      | BaseP | CurrP | Boosts | CPU Ticks\n");
    serial_puts("----+------------------+------------+-------+-------+--------+----------\n");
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

        print_padded_uint(proc->base_priority, 5);
        serial_puts(" | ");
        print_padded_uint(proc->current_priority, 5);
        serial_puts(" | ");
        print_padded_uint(proc->age_boosts, 6);
        serial_puts(" | ");
        serial_put_uint(proc->cpu_ticks);
        serial_puts("\n");
    }
}
