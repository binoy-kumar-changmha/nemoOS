#ifndef PROCESS_H
#define PROCESS_H

#include "types.h"

#define MAX_PROCS    16
#define MAX_NAME_LEN 24

typedef enum {
    PROC_UNUSED = 0,
    PROC_READY,
    PROC_CURRENT,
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
    uint32_t     cpu_ticks;
} pcb_t;

// process table setup and creation
void    proc_init(void);
int32_t proc_create(const char* name, proc_entry_t entry);

// state changes and cleanup
void    proc_set_state(int32_t pid, proc_state_t new_state);
int32_t proc_terminate(int32_t pid);
void    proc_exit(void);
void    proc_release_old_stacks(void);
void    proc_clean_terminated(void);
int     proc_has_ready_worker(void);

// utility getters and printer
int32_t      proc_get_current_pid(void);
void         proc_set_current_pid(int32_t pid);
pcb_t*       proc_get_current(void);
pcb_t*       proc_get_by_pid(int32_t pid);
proc_state_t proc_get_state(int32_t pid);
const char*  proc_state_name(proc_state_t state);
uint32_t     proc_get_count(void);
void         proc_print_table(void);

#endif
