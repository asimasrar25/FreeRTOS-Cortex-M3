# FreeRTOS Cortex-M3 Port — Bare-Metal RTOS Bring-Up

A complete, production-style FreeRTOS port for ARM Cortex-M3 (STM32F103) running on QEMU.
This project implements all components from scratch: custom startup assembly, vector table,
linker script, context switching, scheduler integration, and debugging infrastructure.

## Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                        Application Layer                         │
│  main.c │ tasks.c │ demo_tasks.c                                │
├─────────────────────────────────────────────────────────────────┤
│                        FreeRTOS Kernel                           │
│  tasks.c │ list.c │ queue.c │ heap_4.c │ timers.h               │
├─────────────────────────────────────────────────────────────────┤
│                     Port Layer (ARM CM3)                         │
│  port.c │ portmacro.h │ portASM.s                               │
├─────────────────────────────────────────────────────────────────┤
│                        Driver Layer                              │
│  uart.c │ systick.c │ interrupt.c                               │
├─────────────────────────────────────────────────────────────────┤
│                     Hardware Abstraction                         │
│  stm32f103.h │ system_init.c                                    │
├─────────────────────────────────────────────────────────────────┤
│                        Startup Code                              │
│  boot.s │ vector_table.c │ linker/stm32_flash.ld               │
├─────────────────────────────────────────────────────────────────┤
│                    ARM Cortex-M3 Hardware                        │
│  NVIC │ SysTick │ SCB │ MSP/PSP │ PendSV │ SVC                 │
└─────────────────────────────────────────────────────────────────┘
```

## Prerequisites

```bash
# ARM GCC Toolchain
sudo apt install gcc-arm-none-eabi

# QEMU ARM System Emulator
sudo apt install qemu-system-arm

# GDB for ARM (for debugging)
sudo apt install gdb-multiarch
```

## Build

```bash
make
```

Produces:
- `build/firmware.elf` — ELF with debug symbols (for GDB)
- `build/firmware.bin` — Raw binary (for flashing real hardware)
- `build/firmware.map` — Linker map (for memory analysis)

## Run in QEMU

```bash
# Normal execution (output to terminal)
make qemu

# Or use the script
./scripts/run_qemu.sh
```

Expected output:
```
========================================
  FreeRTOS Cortex-M3 Port
  Target: STM32F103 (QEMU)
  Clock:  72 MHz (PLL from HSI)
  Tick:   1000 Hz (1 ms period)
========================================

[BOOT] Creating tasks...
[BOOT] Starting FreeRTOS scheduler...
[TICK 0] [PERIODIC] Iteration 1 (jitter: 0 ticks)
[TICK 0] [COUNT] Counter = 1
[TICK 0] [LED] ON  (PC13 = LOW)
[TICK 250] [COUNT] Counter = 2
[TICK 500] [LED] OFF (PC13 = HIGH)
...
```

Press `Ctrl-A X` to exit QEMU.

## Debug with GDB

```bash
# Terminal 1: Start QEMU with GDB server
make debug

# Terminal 2: Connect GDB
make gdb

# Or use the full debugging script
./scripts/debug_gdb.sh
```

### Useful GDB commands once connected:

```gdb
task-info           # Show current task name, priority, stack
dump-frame          # Dump exception frame from PSP
ready-tasks         # Show ready list occupancy
cortex-m3-regs      # Show BASEPRI, CONTROL, MSP, PSP

# Standard commands
info registers      # All CPU registers
x/16x $psp         # Dump 16 words from task stack
p *pxCurrentTCB    # Inspect current task's TCB
bt                  # Backtrace (when stopped in a task)
```

## Project Structure

```
freertos-cortexm3-port/
├── Makefile                    Build system
├── linker/
│   └── stm32_flash.ld         Custom linker script (FLASH/SRAM layout)
├── startup/
│   ├── boot.s                 Reset handler, .data copy, .bss zero
│   ├── vector_table.c         Interrupt vector table (67 entries)
│   └── system_init.c          Clock, flash, peripheral initialization
├── kernel/
│   ├── portable/GCC/ARM_CM3/
│   │   ├── port.c             Scheduler startup, critical sections
│   │   ├── portmacro.h        Architecture types, yield macro
│   │   └── portASM.s          PendSV handler, SVC handler (context switch)
│   └── FreeRTOS-Kernel/
│       ├── tasks.c            Task scheduler implementation
│       ├── list.c             Linked list operations
│       ├── queue.c            Queue/semaphore implementation
│       └── heap_4.c           Dynamic memory allocator
├── drivers/
│   ├── systick.c              SysTick timer (scheduler tick source)
│   ├── uart.c                 USART1 driver with printf
│   └── interrupt.c            NVIC utilities, HardFault handler
├── app/
│   ├── main.c                 Application entry, hooks
│   ├── tasks.c                LED and counter tasks
│   └── demo_tasks.c           Monitor and periodic tasks
├── include/
│   ├── stm32f103.h            Register definitions (CMSIS-style)
│   ├── FreeRTOSConfig.h       Kernel configuration
│   └── drivers.h              Driver API declarations
├── scripts/
│   ├── run_qemu.sh            QEMU launch script
│   ├── debug_gdb.sh           GDB connection script
│   ├── gdb_init.gdb           GDB init with custom commands
│   └── flash_layout.py        Memory visualization tool
├── docs/
│   ├── boot_process.md        Startup sequence documentation
│   ├── context_switch.md      Context switch internals
│   ├── scheduler_flow.md      Scheduling algorithm details
│   ├── memory_layout.md       Memory map and sections
│   ├── interrupt_flow.md      Exception handling details
│   └── debugging.md           GDB debugging guide
└── tests/
    └── test_context_switch.c   Register preservation tests
```

## Key Technical Details

### Boot Sequence
1. Hardware loads MSP from vector table[0], PC from vector table[1]
2. `Reset_Handler` copies .data, zeros .bss, calls `SystemInit()`
3. `main()` initializes UART, creates tasks, starts scheduler
4. `xPortStartScheduler()` configures SysTick, triggers SVC
5. `vPortSVCHandler` launches first task (highest priority ready)

### Context Switch (PendSV)
1. Hardware pushes R0-R3, R12, LR, PC, xPSR onto PSP (automatic)
2. PendSV handler saves R4-R11 onto current task's stack
3. Stores PSP in current TCB's `pxTopOfStack`
4. Calls `vTaskSwitchContext()` to select next task
5. Loads new task's PSP from its TCB
6. Restores R4-R11 from new task's stack
7. Returns via EXC_RETURN — hardware pops R0-R3, R12, LR, PC, xPSR

### Scheduling
- Fixed-priority preemptive with round-robin time slicing
- 8 priority levels (0=lowest/idle, 7=highest)
- 1ms tick period (1000 Hz SysTick)
- PendSV at lowest priority prevents ISR corruption

### Memory
- 64KB Flash: vector table + code + constants + .data initializers
- 20KB SRAM: .data + .bss + 8KB heap (task stacks) + 1KB MSP stack
- heap_4 allocator with coalescing (handles fragmentation)

## Demo Tasks

| Task | Priority | Period | Purpose |
|------|----------|--------|---------|
| PERIODIC | 4 | 1000ms | Precise timing, preemption demo |
| COUNTER | 3 | 250ms | Increment counter, stack monitoring |
| LED | 2 | 500ms | Simulated GPIO toggle |
| MONITOR | 1 | 2000ms | System health reporting |
| IDLE | 0 | — | Low-power hook, cleanup |

## Memory Visualization

```bash
python3 scripts/flash_layout.py
```

## Skills Demonstrated

- ARM Cortex-M3 architecture (registers, modes, exceptions)
- RTOS kernel internals (scheduler, context switch, tick processing)
- Bare-metal firmware bring-up (startup code, linker scripts)
- Low-level assembly programming (PendSV, SVC handlers)
- Embedded debugging (GDB, register inspection, fault analysis)
- Memory management (heap allocator, stack overflow detection)
- Hardware driver development (UART, SysTick, NVIC)
- Build system design (Makefile, cross-compilation)

## References

- ARM Cortex-M3 Technical Reference Manual (ARM DDI 0337)
- ARMv7-M Architecture Reference Manual (ARM DDI 0403)
- STM32F103 Reference Manual (RM0008)
- FreeRTOS Kernel Documentation (freertos.org)
