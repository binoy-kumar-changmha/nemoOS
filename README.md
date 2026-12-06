# kacchiOS — CSE 3202 Operating Systems Sessional Project

## Team Information
- **Team ID:** `Series_22_Section_C_Group_06`
- **Course:** CSE 3202 — Operating Systems Sessional (RUET)
- **Session:** 2022–23

| Roll | Name | Component | Assigned Sub-Module |
|------|------|-----------|---------------------|
| 2203154 | A B M Risalat | Process Manager | Process table (`proc_table[16]`), state transition (`proc_set_state()`), and utilities (`proc_print_table()`, `ps`) |
| 2203163 | Niyaj Morshadin | Process Manager | Process lifecycle (`proc_init()`, `proc_create()`, `process_wrapper()`, `proc_terminate()`, `proc_exit()`, `spawn`/`kill`/`clean`) |
| 2203172 | Soyeb Azam Sifat | Scheduler | 8259 PIC/IDT, 100 Hz PIT timer (`idt.c`, `interrupts.S`), `switch_context()` (`context_switch.S`), and `irq_save()`/`irq_restore()` |
| 2203173 | Md. Newaj Sharif | Scheduler | Round-Robin policy (`choose_next_process()`, `run_scheduler()`), `sched_on_tick()`, configurable quantum (`sched_set_quantum()`), and `demo_rr`/`quantum`/`ticks` |
| 2203174 | Shemanto Debnath | Memory Manager | Fixed-block kernel heap (`heap_used[64]`, `kmalloc()`, `kfree()`) and stats (`mem_get_stats()`, `mem_print_stats()`) |
| 2203181 | Binoy Kumar Chakma | Memory Manager | Physical memory layout after `__kernel_end` (`align_up()`, `mem_init()`) and 4 KB stack pool (`mem_alloc_stack()`, `mem_free_stack()`) |

---

## Implemented Components

1. **Memory Manager (`src/memory.h`, `src/memory.c`)**
   - 4 KB-aligned stack pool (`mem_alloc_stack`, `mem_free_stack`) for up to 16 processes.
   - Fixed-block kernel heap (`kmalloc`, `kfree`) with 64 x 1 KB blocks and usage statistics (`mem_get_stats`, `mem_print_stats`).

2. **Process Manager (`src/process.h`, `src/process.c`)**
   - Static PCB table (`proc_table[16]`) with states `PROC_UNUSED`, `PROC_READY`, `PROC_CURRENT`, and `PROC_TERMINATED`.
   - Process creation (`proc_create`), state transitions (`proc_set_state`), termination (`proc_terminate`, `proc_exit`), and process utility functions (`proc_get_current`, `proc_get_by_pid`, `proc_get_state`, `proc_get_count`, `proc_print_table`).

3. **Scheduler & Timer (`src/scheduler.h`, `src/scheduler.c`, `src/context_switch.S`, `src/idt.c`)**
   - Preemptive **Round-Robin** scheduling (`choose_next_process`, `run_scheduler`) with configurable time quantum (`sched_set_quantum`, `sched_get_quantum`).
   - 32-bit x86 context switching (`switch_context`) driven by a 100 Hz PIT timer (IRQ0 -> INT 32).

---

## Build & Run

The `Makefile` auto-detects **macOS** (`i686-elf-gcc`) and **Linux / WSL Ubuntu** (`gcc -m32`):
```bash
cd src
make clean && make && make run
```

Prerequisites if not already installed:
- **Ubuntu / WSL:** `sudo apt update && sudo apt install -y build-essential qemu-system-x86 gcc-multilib`
- **macOS:** `brew install qemu i686-elf-gcc`

### Interactive Shell Commands
`help`, `ps`, `mem`, `memtest`, `demo_rr`, `spawn`, `kill <pid>`, `clean`, `quantum <n>`, `ticks`
