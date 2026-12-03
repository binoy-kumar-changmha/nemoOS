# kacchiOS — CSE 3202 Operating Systems Sessional Project

## Team Information
- **Team ID:** `Series_22_Section_X_Group_XX`
- **Course:** CSE 3202 — Operating Systems Sessional (RUET)
- **Session:** 2022–23

| Subsystem (Pair) | Roll | Member Name | Specific Sub-Module |
|------------------|------|-------------|---------------------|
| Memory Manager | `[Roll]` | Binoy Kumar Chakma | Physical memory layout & 4 KB stack pool (`mem_init`, `mem_alloc_stack`, `mem_free_stack`) |
| Memory Manager | `[Roll]` | Shemanto Debnath | First-Fit kernel heap, splitting/coalescing & stats (`kmalloc`, `kfree`, `mem_get_stats`) |
| Process Manager | `[Roll]` | Niyaj Morshadin | Process table (`proc_table`) & lifecycle (`proc_init`, `proc_create`, `proc_terminate`, `proc_exit`) |
| Process Manager | `[Roll]` | A B M Risalat | Extra states (`PROC_BLOCKED`, `PROC_SLEEPING`), IPC (`ipc_send`, `ipc_receive`) & utilities (`proc_print_table`) |
| Scheduler & Timer | `[Roll]` | Soyeb Azam Sifat | 8259 PIC/IDT, 100 Hz PIT timer (`idt.c`, `interrupts.S`) & context switch (`switch_context` in `context_switch.S`) |
| Scheduler & Timer | `[Roll]` | Md. Newaj Sharif | Priority Round-Robin policy, configurable quantum & aging (`scheduler.c`, `demo_rr`, `demo_aging`) |

---

## Implemented Components

1. **Memory Manager (`src/memory.h`, `src/memory.c`)**
   - 4 KB-aligned stack pool (`mem_alloc_stack`, `mem_free_stack`) for up to 16 processes.
   - First-Fit dynamic kernel heap (`kmalloc`, `kfree`) using `heap_block_t` with block splitting and adjacent coalescing.

2. **Process Manager & IPC (`src/process.h`, `src/process.c`)**
   - Static PCB table (`proc_table[16]`) with states `PROC_UNUSED`, `PROC_READY`, `PROC_CURRENT`, `PROC_BLOCKED`, `PROC_SLEEPING`, and `PROC_TERMINATED`.
   - Process creation (`proc_create`), state transitions (`proc_set_state`), termination (`proc_terminate`, `proc_exit`), and XINU-style message passing (`ipc_send`, `ipc_receive`).

3. **Scheduler & Timer (`src/scheduler.h`, `src/scheduler.c`, `src/context_switch.S`, `src/idt.c`)**
   - Priority-based Round-Robin scheduling (`choose_next_process`, `run_scheduler`) with Aging (`sched_set_aging`) and configurable quantum (`sched_set_quantum`).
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
`help`, `ps`, `mem`, `memtest`, `demo_rr`, `demo_ipc`, `demo_aging`, `spawn`, `kill <pid>`, `clean`, `quantum <n>`, `aging on`, `aging off`, `ticks`
# nemoOS
