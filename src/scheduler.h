#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "types.h"

#define DEFAULT_QUANTUM 5
#define AGING_INTERVAL  10

void     sched_init(void);
void     sched_on_tick(void);
void     sched_yield(void);

void     sched_set_quantum(uint32_t ticks);
uint32_t sched_get_quantum(void);

void     sched_set_aging(uint8_t enabled);
uint8_t  sched_get_aging(void);

uint32_t sched_get_ticks(void);

#endif
