#ifndef MEMORY_H
#define MEMORY_H

#include "types.h"

#define MAX_STACK_SLOTS    16
#define DEFAULT_STACK_SIZE 4096

typedef struct {
    uint32_t heap_total;
    uint32_t heap_used;
    uint32_t heap_free;
    uint32_t heap_blocks;
    uint32_t stack_slots_total;
    uint32_t stack_slots_used;
} mem_stats_t;

void  mem_init(void);
void* mem_alloc_stack(uint32_t size);
void  mem_free_stack(void* stack_base);

void* kmalloc(size_t size);
void  kfree(void* ptr);

void  mem_get_stats(mem_stats_t* stats);
void  mem_print_stats(void);

#endif
