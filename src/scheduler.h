#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "types.h"

#define DEFAULT_QUANTUM 5

void     sched_init(void);
void     sched_on_tick(void);
void     sched_yield(void);

void     sched_set_quantum(uint32_t ticks);
uint32_t sched_get_quantum(void);

uint32_t sched_get_ticks(void);

#endif
