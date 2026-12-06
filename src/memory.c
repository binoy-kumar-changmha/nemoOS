#include "memory.h"
#include "io.h"
#include "serial.h"

extern uint32_t __kernel_end;

// ---- pool state ----

static uint32_t stack_pool_base = 0;
static uint8_t  stack_used[MAX_STACK_SLOTS];

static uint32_t heap_pool_base = 0;
static uint8_t  heap_used[MAX_HEAP_BLOCKS];

static uint32_t align_up(uint32_t value, uint32_t alignment) {
    return (value + alignment - 1U) & ~(alignment - 1U);
}

// ---- memory manager init ----

void mem_init(void) {
    // start memory right after kernel, aligned to 4KB
    uint32_t start = align_up((uint32_t)&__kernel_end, 4096U);

    // stack pool comes first (16 x 4KB)
    stack_pool_base = start;
    for (int i = 0; i < MAX_STACK_SLOTS; i++) {
        stack_used[i] = 0;
    }

    // heap pool starts right after stack pool (64 x 1KB)
    heap_pool_base = stack_pool_base + (MAX_STACK_SLOTS * DEFAULT_STACK_SIZE);
    for (int i = 0; i < MAX_HEAP_BLOCKS; i++) {
        heap_used[i] = 0;
    }
}

// ---- stack allocation and free ----

void* mem_alloc_stack(uint32_t size) {
    if (size == 0 || size > DEFAULT_STACK_SIZE) {
        return NULL;
    }

    uint32_t saved_flags = irq_save();

    // look for the first free 4KB stack slot
    for (int i = 0; i < MAX_STACK_SLOTS; i++) {
        if (!stack_used[i]) {
            stack_used[i] = 1;
            uint32_t address = stack_pool_base + (uint32_t)(i * DEFAULT_STACK_SIZE);
            irq_restore(saved_flags);
            return (void*)address;
        }
    }

    irq_restore(saved_flags);
    return NULL;
}

void mem_free_stack(void* stack_base) {
    if (stack_base == NULL) {
        return;
    }

    // check if address belongs to stack pool
    uint32_t address = (uint32_t)stack_base;
    if (address < stack_pool_base) {
        return;
    }

    uint32_t offset = address - stack_pool_base;
    if (offset % DEFAULT_STACK_SIZE != 0) {
        return;
    }

    uint32_t slot_index = offset / DEFAULT_STACK_SIZE;
    if (slot_index < MAX_STACK_SLOTS) {
        uint32_t saved_flags = irq_save();
        stack_used[slot_index] = 0;
        irq_restore(saved_flags);
    }
}

// ---- heap allocation and free ----

void* kmalloc(size_t size) {
    if (size == 0 || size > HEAP_BLOCK_SIZE) {
        return NULL;
    }

    uint32_t saved_flags = irq_save();

    // look for the first free 1KB heap block
    for (int i = 0; i < MAX_HEAP_BLOCKS; i++) {
        if (!heap_used[i]) {
            heap_used[i] = 1;
            uint32_t address = heap_pool_base + (uint32_t)(i * HEAP_BLOCK_SIZE);
            irq_restore(saved_flags);
            return (void*)address;
        }
    }

    irq_restore(saved_flags);
    return NULL;
}

void kfree(void* ptr) {
    if (ptr == NULL) {
        return;
    }

    // check if address belongs to heap pool
    uint32_t address = (uint32_t)ptr;
    if (address < heap_pool_base) {
        return;
    }

    uint32_t offset = address - heap_pool_base;
    if (offset % HEAP_BLOCK_SIZE != 0) {
        return;
    }

    uint32_t block_index = offset / HEAP_BLOCK_SIZE;
    if (block_index < MAX_HEAP_BLOCKS) {
        uint32_t saved_flags = irq_save();
        heap_used[block_index] = 0;
        irq_restore(saved_flags);
    }
}

// ---- memory statistics ----

void mem_get_stats(mem_stats_t* stats) {
    if (stats == NULL) {
        return;
    }

    uint32_t saved_flags = irq_save();
    stats->heap_blocks_total = MAX_HEAP_BLOCKS;
    stats->heap_blocks_used = 0;
    stats->heap_bytes_used = 0;
    stats->heap_bytes_free = 0;
    stats->stack_slots_total = MAX_STACK_SLOTS;
    stats->stack_slots_used = 0;

    for (int i = 0; i < MAX_STACK_SLOTS; i++) {
        if (stack_used[i]) {
            stats->stack_slots_used++;
        }
    }
    for (int i = 0; i < MAX_HEAP_BLOCKS; i++) {
        if (heap_used[i]) {
            stats->heap_blocks_used++;
        }
    }

    stats->heap_bytes_used = stats->heap_blocks_used * HEAP_BLOCK_SIZE;
    stats->heap_bytes_free = (MAX_HEAP_BLOCKS - stats->heap_blocks_used) * HEAP_BLOCK_SIZE;
    irq_restore(saved_flags);
}

void mem_print_stats(void) {
    mem_stats_t stats;
    mem_get_stats(&stats);

    serial_puts("--- Memory Manager Stats ---\n");
    serial_puts("Heap Used  : "); serial_put_uint(stats.heap_bytes_used); serial_puts(" bytes\n");
    serial_puts("Heap Free  : "); serial_put_uint(stats.heap_bytes_free); serial_puts(" bytes\n");
    serial_puts("Heap Blocks: "); serial_put_uint(stats.heap_blocks_used);
    serial_puts("/"); serial_put_uint(stats.heap_blocks_total); serial_puts(" used\n");
    serial_puts("Stack Slots: "); serial_put_uint(stats.stack_slots_used);
    serial_puts("/"); serial_put_uint(stats.stack_slots_total); serial_puts(" used\n");
}
