#include "scheduler.h"
#include "io.h"
#include "process.h"

extern void switch_context(uint32_t** old_esp, uint32_t* new_esp);

static volatile uint32_t system_ticks = 0;
static uint32_t quantum_ticks = DEFAULT_QUANTUM;
static uint32_t rem_ticks = DEFAULT_QUANTUM;

// reset tick counter and time quantum
void sched_init(void) {
    system_ticks = 0;
    quantum_ticks = DEFAULT_QUANTUM;
    rem_ticks = DEFAULT_QUANTUM;
}

// round-robin search starting after current_pid
static int32_t choose_next_process(int32_t current_pid) {
    for (int step = 1; step <= MAX_PROCS; step++) {
        int32_t pid = (current_pid + step) % MAX_PROCS;
        pcb_t* proc = proc_get_by_pid(pid);
        if (proc != NULL && proc->state == PROC_READY) {
            return pid;
        }
    }
    return 0;
}

// pick next READY process and switch context if needed
static void run_scheduler(void) {
    uint32_t saved_flags = irq_save();

    int32_t prev_id = proc_get_current_pid();
    pcb_t*  prev_proc = proc_get_by_pid(prev_id);

    // put current process back into READY queue if still running
    if (prev_proc != NULL && prev_proc->state == PROC_CURRENT) {
        proc_set_state(prev_id, PROC_READY);
    }

    int32_t next_id = choose_next_process(prev_id);
    pcb_t*  next_proc = proc_get_by_pid(next_id);

    rem_ticks = quantum_ticks;
    if (next_proc != NULL) {
        proc_set_state(next_id, PROC_CURRENT);
    }

    if (next_id == prev_id || prev_proc == NULL || next_proc == NULL) {
        irq_restore(saved_flags);
        return;
    }

    proc_set_current_pid(next_id);
    switch_context(&prev_proc->esp, next_proc->esp);

    // safely clean up old stacks after switching away
    proc_release_old_stacks();
    irq_restore(saved_flags);
}

// called on every 100Hz timer interrupt
void sched_on_tick(void) {
    system_ticks++;

    pcb_t* current = proc_get_current();
    if (current != NULL) {
        current->cpu_ticks++;
    }

    if (rem_ticks > 0) {
        rem_ticks--;
    }
    if (rem_ticks == 0) {
        run_scheduler();
    }
}

void sched_yield(void) {
    run_scheduler();
}

// change time quantum at runtime
void sched_set_quantum(uint32_t new_q) {
    if (new_q == 0) {
        return;
    }
    uint32_t saved_flags = irq_save();
    quantum_ticks = new_q;
    if (rem_ticks > new_q) {
        rem_ticks = new_q;
    }
    irq_restore(saved_flags);
}

uint32_t sched_get_quantum(void) {
    return quantum_ticks;
}

uint32_t sched_get_ticks(void) {
    return system_ticks;
}
