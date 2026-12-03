#ifndef PROCESS_H
#define PROCESS_H

#include "types.h"

#define MAX_PROCS    16
#define MAX_NAME_LEN 24
#define MAX_MESSAGES 8
#define MAX_PRIORITY 10
#define MIN_PRIORITY 1

typedef enum {
    PROC_UNUSED = 0,
    PROC_READY,
    PROC_CURRENT,
    PROC_BLOCKED,
    PROC_SLEEPING,
    PROC_TERMINATED
} proc_state_t;

typedef void (*proc_entry_t)(void);

typedef struct {
    int32_t      pid;
    char         name[MAX_NAME_LEN];
    proc_state_t state;

    uint32_t*    esp;
    void*        stack_base;
    uint32_t     stack_size;
    proc_entry_t entry;

    uint32_t     base_priority;
    uint32_t     current_priority;
    uint32_t     wait_ticks;
    uint32_t     age_boosts;
    uint32_t     cpu_ticks;
    uint32_t     sleep_until;

    uint32_t     inbox[MAX_MESSAGES];
    uint32_t     inbox_head;
    uint32_t     inbox_tail;
    uint32_t     inbox_count;
} pcb_t;

void    proc_init(void);
int32_t proc_create(const char* name, proc_entry_t entry, uint32_t priority);

void    proc_set_state(int32_t pid, proc_state_t new_state);
int32_t proc_terminate(int32_t pid);
void    proc_exit(void);
void    proc_release_old_stacks(void);
void    proc_clean_terminated(void);
void    proc_sleep(uint32_t ticks);

int32_t  ipc_send(int32_t dest_pid, uint32_t message);
uint32_t ipc_receive(void);

int32_t      proc_get_current_pid(void);
void         proc_set_current_pid(int32_t pid);
pcb_t*       proc_get_current(void);
pcb_t*       proc_get_by_pid(int32_t pid);
proc_state_t proc_get_state(int32_t pid);
const char*  proc_state_name(proc_state_t state);
uint32_t     proc_get_count(void);
void         proc_print_table(void);

#endif
