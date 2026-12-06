#include "memory.h"
#include "io.h"
#include "serial.h"

extern uint32_t __kernel_end;

static uint32_t stack_pool_base = 0;
static uint8_t  stack_used[MAX_STACK_SLOTS];

static uint32_t heap_pool_base = 0;
static uint8_t  heap_used[MAX_HEAP_BLOCKS];

/* round value up to next alignment boundary */
static uint32_t align_up(uint32_t val, uint32_t align) {
    return (val + align - 1U) & ~(align - 1U);
}

/* setup stack pool and heap pool right after kernel */
void mem_init(void) {
    uint32_t base = align_up((uint32_t)&__kernel_end, 4096U);

    stack_pool_base = base;
    for (int i = 0; i < MAX_STACK_SLOTS; i++) {
        stack_used[i] = 0;
    }

    heap_pool_base = stack_pool_base + (MAX_STACK_SLOTS * DEFAULT_STACK_SIZE);
    for (int i = 0; i < MAX_HEAP_BLOCKS; i++) {
        heap_used[i] = 0;
    }
}

/* find a free 4KB slot for a new process stack */
void* mem_alloc_stack(uint32_t size) {
    if (size == 0 || size > DEFAULT_STACK_SIZE) {
        return NULL;
    }

    uint32_t flags = irq_save();
    for (int i = 0; i < MAX_STACK_SLOTS; i++) {
        if (stack_used[i] == 0) {
            stack_used[i] = 1;
            uint32_t addr = stack_pool_base + (uint32_t)(i * DEFAULT_STACK_SIZE);
            irq_restore(flags);
            return (void*)addr;
        }
    }
    irq_restore(flags);
    return NULL;
}

/* release stack slot back to pool */
void mem_free_stack(void* stack_base) {
    if (stack_base == NULL) {
        return;
    }

    uint32_t addr = (uint32_t)stack_base;
    if (addr < stack_pool_base) {
        return;
    }

    uint32_t off = addr - stack_pool_base;
    if (off % DEFAULT_STACK_SIZE != 0) {
        return;
    }

    uint32_t idx = off / DEFAULT_STACK_SIZE;
    if (idx < MAX_STACK_SLOTS) {
        uint32_t flags = irq_save();
        stack_used[idx] = 0;
        irq_restore(flags);
    }
}

// Allocate one 1KB block from the heap pool
void* kmalloc(size_t size)
{
    if (size == 0 || size > HEAP_BLOCK_SIZE)
    {
        return NULL;
    }

    uint32_t saved_flags = irq_save();

    // Scan for the first unused heap block
    for (int k = 0; k < MAX_HEAP_BLOCKS; k++)
    {
        if (!heap_used[k])
        {
            heap_used[k] = 1;
            uint32_t block_addr = heap_pool_base + (uint32_t)(k * HEAP_BLOCK_SIZE);
            irq_restore(saved_flags);
            return (void*)block_addr;
        }
    }

    irq_restore(saved_flags);
    return NULL;
}

// Free a previously allocated heap block
void kfree(void* ptr)
{
    if (ptr == NULL)
    {
        return;
    }

    uint32_t block_addr = (uint32_t)ptr;
    if (block_addr < heap_pool_base)
    {
        return;
    }

    uint32_t offset = block_addr - heap_pool_base;
    if (offset % HEAP_BLOCK_SIZE != 0)
    {
        return;
    }

    uint32_t blk_idx = offset / HEAP_BLOCK_SIZE;
    if (blk_idx < MAX_HEAP_BLOCKS)
    {
        uint32_t saved_flags = irq_save();
        heap_used[blk_idx] = 0;
        irq_restore(saved_flags);
    }
}

// Count used and free blocks across stack and heap pools
void mem_get_stats(mem_stats_t* stats)
{
    if (stats == NULL)
    {
        return;
    }

    uint32_t saved_flags = irq_save();
    stats->heap_blocks_total = MAX_HEAP_BLOCKS;
    stats->heap_blocks_used = 0;
    stats->stack_slots_total = MAX_STACK_SLOTS;
    stats->stack_slots_used = 0;

    for (int k = 0; k < MAX_STACK_SLOTS; k++)
    {
        if (stack_used[k])
        {
            stats->stack_slots_used++;
        }
    }

    for (int k = 0; k < MAX_HEAP_BLOCKS; k++)
    {
        if (heap_used[k])
        {
            stats->heap_blocks_used++;
        }
    }

    stats->heap_bytes_used = stats->heap_blocks_used * HEAP_BLOCK_SIZE;
    stats->heap_bytes_free = (MAX_HEAP_BLOCKS - stats->heap_blocks_used) * HEAP_BLOCK_SIZE;
    irq_restore(saved_flags);
}

// Print current memory stats over serial
void mem_print_stats(void)
{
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
