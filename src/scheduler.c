#include "scheduler.h"
#include "io.h"
#include "process.h"

extern void switch_context(uint32_t** old_esp, uint32_t* new_esp);

static volatile uint32_t system_ticks = 0;
static uint32_t quantum_ticks = DEFAULT_QUANTUM;
static uint32_t ticks_left = DEFAULT_QUANTUM;
static uint8_t  use_aging = 1;

void sched_init(void) {
    system_ticks = 0;
    quantum_ticks = DEFAULT_QUANTUM;
    ticks_left = DEFAULT_QUANTUM;
    use_aging = 1;
}

static int32_t choose_next_process(int32_t current_pid) {
    int32_t  chosen_pid = -1;
    uint32_t highest_priority = 0;

    for (int offset = 1; offset <= MAX_PROCS; offset++) {
        int32_t pid = (current_pid + offset) % MAX_PROCS;
        if (pid == 0) {
            continue;
        }
        pcb_t* proc = proc_get_by_pid(pid);
        if (proc == NULL || proc->state != PROC_READY) {
            continue;
        }
        if (chosen_pid == -1 || proc->current_priority > highest_priority) {
            chosen_pid = pid;
            highest_priority = proc->current_priority;
        }
    }

    return (chosen_pid != -1) ? chosen_pid : 0;
}

static void run_scheduler(void) {
    uint32_t saved_flags = irq_save();

    int32_t prev_pid = proc_get_current_pid();
    pcb_t*  prev_proc = proc_get_by_pid(prev_pid);

    if (prev_proc != NULL && prev_proc->state == PROC_CURRENT) {
        proc_set_state(prev_pid, PROC_READY);
    }

    int32_t next_pid = choose_next_process(prev_pid);
    pcb_t*  next_proc = proc_get_by_pid(next_pid);

    ticks_left = quantum_ticks;
    if (next_proc != NULL) {
        proc_set_state(next_pid, PROC_CURRENT);
        next_proc->current_priority = next_proc->base_priority;
        next_proc->wait_ticks = 0;
    }

    if (next_pid == prev_pid || prev_proc == NULL || next_proc == NULL) {
        irq_restore(saved_flags);
        return;
    }

    proc_set_current_pid(next_pid);
    switch_context(&prev_proc->esp, next_proc->esp);

    proc_release_old_stacks();
    irq_restore(saved_flags);
}

void sched_on_tick(void) {
    system_ticks++;

    pcb_t* current = proc_get_current();
    if (current != NULL) {
        current->cpu_ticks++;
    }

    for (int i = 1; i < MAX_PROCS; i++) {
        pcb_t* proc = proc_get_by_pid(i);
        if (proc == NULL) {
            continue;
        }

        if (proc->state == PROC_SLEEPING && system_ticks >= proc->sleep_until) {
            proc_set_state(i, PROC_READY);
        }

        if (use_aging && proc->state == PROC_READY) {
            proc->wait_ticks++;
            if (proc->wait_ticks >= AGING_INTERVAL) {
                proc->wait_ticks = 0;
                if (proc->current_priority < MAX_PRIORITY) {
                    proc->current_priority++;
                    proc->age_boosts++;
                }
            }
        }
    }

    if (ticks_left > 0) {
        ticks_left--;
    }
    if (ticks_left == 0) {
        run_scheduler();
    }
}

void sched_yield(void) {
    run_scheduler();
}

void sched_set_quantum(uint32_t ticks) {
    if (ticks == 0) {
        return;
    }
    uint32_t saved_flags = irq_save();
    quantum_ticks = ticks;
    if (ticks_left > ticks) {
        ticks_left = ticks;
    }
    irq_restore(saved_flags);
}

uint32_t sched_get_quantum(void) {
    return quantum_ticks;
}

void sched_set_aging(uint8_t enabled) {
    uint32_t saved_flags = irq_save();
    use_aging = enabled ? 1 : 0;
    irq_restore(saved_flags);
}

uint8_t sched_get_aging(void) {
    return use_aging;
}

uint32_t sched_get_ticks(void) {
    return system_ticks;
}
