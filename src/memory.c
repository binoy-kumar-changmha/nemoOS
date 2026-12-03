#include "memory.h"
#include "io.h"
#include "serial.h"

extern uint32_t __kernel_end;

#define MANAGED_MEM_END 0x00500000U
#define HEAP_MAGIC      0x12345678U
#define MIN_BLOCK_SIZE  16U

typedef struct heap_block {
    uint32_t magic;
    uint32_t size;
    uint32_t is_free;
    struct heap_block* prev;
    struct heap_block* next;
} heap_block_t;

static uint32_t stack_pool_base = 0;
static uint8_t  stack_used[MAX_STACK_SLOTS];

static uint32_t      heap_start_addr = 0;
static heap_block_t* heap_head = NULL;
static uint32_t      heap_total_bytes = 0;

static uint32_t align_up(uint32_t value, uint32_t alignment) {
    return (value + alignment - 1U) & ~(alignment - 1U);
}

void mem_init(void) {
    uint32_t start = align_up((uint32_t)&__kernel_end, 4096U);

    stack_pool_base = start;
    for (int i = 0; i < MAX_STACK_SLOTS; i++) {
        stack_used[i] = 0;
    }

    heap_start_addr = stack_pool_base + (MAX_STACK_SLOTS * DEFAULT_STACK_SIZE);
    if (heap_start_addr + sizeof(heap_block_t) >= MANAGED_MEM_END) {
        heap_head = NULL;
        heap_total_bytes = 0;
        return;
    }

    heap_total_bytes = MANAGED_MEM_END - heap_start_addr;
    heap_head = (heap_block_t*)heap_start_addr;
    heap_head->magic = HEAP_MAGIC;
    heap_head->size = heap_total_bytes - sizeof(heap_block_t);
    heap_head->is_free = 1;
    heap_head->prev = NULL;
    heap_head->next = NULL;
}

void* mem_alloc_stack(uint32_t size) {
    if (size == 0 || size > DEFAULT_STACK_SIZE) {
        return NULL;
    }

    uint32_t saved_flags = irq_save();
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

void* kmalloc(size_t size) {
    if (size == 0 || heap_head == NULL) {
        return NULL;
    }

    uint32_t aligned_size = align_up((uint32_t)size, 4U);
    uint32_t saved_flags = irq_save();
    heap_block_t* block = heap_head;

    while (block != NULL) {
        if (block->is_free && block->size >= aligned_size) {
            uint32_t leftover = block->size - aligned_size;
            if (leftover >= sizeof(heap_block_t) + MIN_BLOCK_SIZE) {
                heap_block_t* split_block =
                    (heap_block_t*)((uint8_t*)block + sizeof(heap_block_t) + aligned_size);
                split_block->magic = HEAP_MAGIC;
                split_block->size = leftover - sizeof(heap_block_t);
                split_block->is_free = 1;
                split_block->prev = block;
                split_block->next = block->next;

                if (block->next != NULL) {
                    block->next->prev = split_block;
                }
                block->next = split_block;
                block->size = aligned_size;
            }

            block->is_free = 0;
            void* payload = (void*)((uint8_t*)block + sizeof(heap_block_t));
            irq_restore(saved_flags);
            return payload;
        }
        block = block->next;
    }

    irq_restore(saved_flags);
    return NULL;
}

void kfree(void* ptr) {
    if (ptr == NULL || heap_head == NULL) {
        return;
    }

    uint32_t address = (uint32_t)ptr;
    if (address < heap_start_addr + sizeof(heap_block_t) || address >= MANAGED_MEM_END) {
        return;
    }

    uint32_t saved_flags = irq_save();
    heap_block_t* block = (heap_block_t*)((uint8_t*)ptr - sizeof(heap_block_t));
    if (block->magic != HEAP_MAGIC || block->is_free) {
        irq_restore(saved_flags);
        return;
    }

    block->is_free = 1;

    /* Coalesce with adjacent free blocks */
    if (block->next != NULL && block->next->is_free) {
        heap_block_t* next_block = block->next;
        block->size += sizeof(heap_block_t) + next_block->size;
        block->next = next_block->next;
        if (next_block->next != NULL) {
            next_block->next->prev = block;
        }
        next_block->magic = 0;
    }

    if (block->prev != NULL && block->prev->is_free) {
        heap_block_t* prev_block = block->prev;
        prev_block->size += sizeof(heap_block_t) + block->size;
        prev_block->next = block->next;
        if (block->next != NULL) {
            block->next->prev = prev_block;
        }
        block->magic = 0;
    }

    irq_restore(saved_flags);
}

void mem_get_stats(mem_stats_t* stats) {
    if (stats == NULL) {
        return;
    }

    uint32_t saved_flags = irq_save();
    stats->heap_total = heap_total_bytes;
    stats->heap_used = 0;
    stats->heap_free = 0;
    stats->heap_blocks = 0;
    stats->stack_slots_total = MAX_STACK_SLOTS;
    stats->stack_slots_used = 0;

    for (int i = 0; i < MAX_STACK_SLOTS; i++) {
        if (stack_used[i]) {
            stats->stack_slots_used++;
        }
    }

    heap_block_t* block = heap_head;
    while (block != NULL) {
        stats->heap_blocks++;
        if (block->is_free) {
            stats->heap_free += block->size;
        } else {
            stats->heap_used += block->size;
        }
        block = block->next;
    }
    irq_restore(saved_flags);
}

void mem_print_stats(void) {
    mem_stats_t stats;
    mem_get_stats(&stats);

    serial_puts("--- Memory Manager Stats ---\n");
    serial_puts("Heap Total : "); serial_put_uint(stats.heap_total); serial_puts(" bytes\n");
    serial_puts("Heap Used  : "); serial_put_uint(stats.heap_used);  serial_puts(" bytes\n");
    serial_puts("Heap Free  : "); serial_put_uint(stats.heap_free);  serial_puts(" bytes\n");
    serial_puts("Heap Blocks: "); serial_put_uint(stats.heap_blocks); serial_puts("\n");
    serial_puts("Stack Slots: "); serial_put_uint(stats.stack_slots_used);
    serial_puts("/"); serial_put_uint(stats.stack_slots_total); serial_puts(" used\n");
}
