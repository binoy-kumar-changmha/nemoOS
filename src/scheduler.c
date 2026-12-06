#include "scheduler.h"
#include "io.h"
#include "process.h"

extern void switch_context(uint32_t** old_esp, uint32_t* new_esp);

// ---- scheduler state ----

static volatile uint32_t system_ticks = 0;
static uint32_t quantum_ticks = DEFAULT_QUANTUM;
static uint32_t ticks_left = DEFAULT_QUANTUM;

void sched_init(void) {
    system_ticks = 0;
    quantum_ticks = DEFAULT_QUANTUM;
    ticks_left = DEFAULT_QUANTUM;
}

// ---- picking next process and switching ----

static int32_t choose_next_process(int32_t current_pid) {
    // check next PIDs in a loop to find a READY process
    for (int offset = 1; offset <= MAX_PROCS; offset++) {
        int32_t pid = (current_pid + offset) % MAX_PROCS;
        pcb_t* proc = proc_get_by_pid(pid);
        if (proc != NULL && proc->state == PROC_READY) {
            return pid;
        }
    }
    return 0;
}

static void run_scheduler(void) {
    uint32_t saved_flags = irq_save();

    int32_t prev_pid = proc_get_current_pid();
    pcb_t*  prev_proc = proc_get_by_pid(prev_pid);

    // move current process back to READY if it was still running
    if (prev_proc != NULL && prev_proc->state == PROC_CURRENT) {
        proc_set_state(prev_pid, PROC_READY);
    }

    int32_t next_pid = choose_next_process(prev_pid);
    pcb_t*  next_proc = proc_get_by_pid(next_pid);

    ticks_left = quantum_ticks;
    if (next_proc != NULL) {
        proc_set_state(next_pid, PROC_CURRENT);
    }

    if (next_pid == prev_pid || prev_proc == NULL || next_proc == NULL) {
        irq_restore(saved_flags);
        return;
    }

    proc_set_current_pid(next_pid);
    switch_context(&prev_proc->esp, next_proc->esp);

    // free stacks of finished processes once we left their stack
    proc_release_old_stacks();
    irq_restore(saved_flags);
}

// ---- timer tick and yield ----

void sched_on_tick(void) {
    system_ticks++;

    pcb_t* current = proc_get_current();
    if (current != NULL) {
        current->cpu_ticks++;
    }

    // switch process when time slice runs out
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

// ---- quantum and tick getters/setters ----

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

uint32_t sched_get_ticks(void) {
    return system_ticks;
}
