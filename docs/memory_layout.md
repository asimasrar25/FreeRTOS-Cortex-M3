# Memory Layout and Organization

## STM32F103C8T6 Physical Memory Map

```
0xFFFFFFFF ┌─────────────────────────────────┐
           │  Cortex-M3 Internal             │
0xE0100000 │  (Debug, NVIC, SysTick, SCB)    │
           ├─────────────────────────────────┤
0xE0000000 │  Private Peripheral Bus         │
           │  (0xE000E000 = SCS base)        │
           ├─────────────────────────────────┤
           │                                 │
           │  (unused address space)         │
           │                                 │
0x40030000 ├─────────────────────────────────┤
           │  AHB Peripherals                │
0x40020000 │  (RCC, DMA, Flash ctrl)         │
           ├─────────────────────────────────┤
           │  APB2 Peripherals               │
0x40010000 │  (GPIOA-G, USART1, SPI1, TIM1) │
           ├─────────────────────────────────┤
           │  APB1 Peripherals               │
0x40000000 │  (USART2-3, SPI2, I2C, TIM2-4) │
           ├─────────────────────────────────┤
           │                                 │
           │  (unused address space)         │
           │                                 │
0x20005000 ├─────────────────────────────────┤
           │  SRAM (20KB)                    │
0x20000000 │  .data + .bss + heap + stack    │
           ├─────────────────────────────────┤
           │                                 │
           │  (unused address space)         │
           │                                 │
0x08010000 ├─────────────────────────────────┤
           │  FLASH (64KB)                   │
0x08000000 │  .isr_vector + .text + .rodata  │
           ├─────────────────────────────────┤
           │  (aliased to 0x00000000)        │
0x00000000 └─────────────────────────────────┘
```

## FLASH Layout (Code Memory)

```
0x08000000 ┌─────────────────────────────────┐
           │  .isr_vector                    │
           │  (268 bytes: 67 vectors × 4)    │
           │  [0] = _estack (Initial MSP)    │
           │  [1] = Reset_Handler            │
           │  [2] = NMI_Handler              │
           │  ...                            │
0x0800010C ├─────────────────────────────────┤
           │  .text                          │
           │  (All executable code)          │
           │  - boot.s (Reset_Handler)       │
           │  - port.c (scheduler startup)   │
           │  - portASM.s (PendSV/SVC)       │
           │  - tasks.c (scheduler logic)    │
           │  - heap_4.c (allocator)         │
           │  - main.c (app entry)           │
           │  - drivers (UART, SysTick)      │
           │  - task functions               │
           ├─────────────────────────────────┤
           │  .rodata                        │
           │  (String literals, const data)  │
           │  - Log format strings           │
           │  - Task names                   │
           ├─────────────────────────────────┤
           │  .data initializers (LMA)       │
           │  (Source for .data copy)        │
           │  Pointed to by _sidata          │
           ├─────────────────────────────────┤
           │  (unused FLASH)                 │
0x0800FFFF └─────────────────────────────────┘
```

## SRAM Layout (Data Memory)

```
0x20000000 ┌─────────────────────────────────┐ ← _sdata
           │  .data section                  │
           │  (Initialized globals)          │
           │  - SystemCoreClock = 72000000   │
           │  - uart_tx_buffer              │
           ├─────────────────────────────────┤ ← _edata / _sbss
           │  .bss section                   │
           │  (Zero-initialized globals)     │
           │  - pxCurrentTCB                 │
           │  - pxReadyTasksLists[]          │
           │  - xTickCount                   │
           │  - xDelayedTaskList1/2          │
           ├─────────────────────────────────┤ ← _ebss / _heap_start
           │  HEAP (8KB)                     │
           │  ┌─────────────────────────┐    │
           │  │ FreeRTOS heap_4 pool    │    │
           │  │ (ucHeap[8192])          │    │
           │  │                         │    │
           │  │ Task stacks allocated   │    │
           │  │ from here:              │    │
           │  │  - IDLE:     512 bytes  │    │
           │  │  - LED:     1024 bytes  │    │
           │  │  - COUNTER: 1024 bytes  │    │
           │  │  - MONITOR: 2048 bytes  │    │
           │  │  - PERIODIC:1024 bytes  │    │
           │  │                         │    │
           │  │ TCBs allocated here:    │    │
           │  │  - ~64 bytes each × 5   │    │
           │  │                         │    │
           │  │ Queue structures:       │    │
           │  │  (if used)              │    │
           │  └─────────────────────────┘    │
           ├─────────────────────────────────┤ ← _heap_end
           │                                 │
           │  (Guard zone - unused)          │
           │                                 │
           ├─────────────────────────────────┤ ← _stack_start
           │  MSP Stack (1KB)                │
           │  (Handler mode / ISR stack)     │
           │  ┌─────────────────────────┐    │
           │  │                         │    │
           │  │  ↑ grows downward       │    │
           │  │                         │    │
           │  │ Used by:                │    │
           │  │  - Exception handlers   │    │
           │  │  - PendSV (context sw)  │    │
           │  │  - SysTick handler      │    │
           │  │  - HardFault handler    │    │
           │  │  - Pre-scheduler code   │    │
           │  └─────────────────────────┘    │
0x20004FFF └─────────────────────────────────┘ ← _estack (Initial MSP)
```

## Task Stack Layout (Per Task, from Heap)

```
Each task gets its own stack (allocated via pvPortMalloc):

Low Address (stack bottom - overflow boundary)
┌─────────────────────────────────┐ ← pxStack (overflow detection)
│  0xA5A5A5A5  (fill pattern)     │   Stack overflow check compares
│  0xA5A5A5A5  (fill pattern)     │   these sentinel values
│  0xA5A5A5A5  (fill pattern)     │
│  0xA5A5A5A5  (fill pattern)     │
├─────────────────────────────────┤
│                                 │
│  (unused stack space)           │   High-water mark tracking:
│  (still has 0xA5 fill)          │   count 0xA5 bytes from bottom
│                                 │
├─────────────────────────────────┤
│                                 │
│  (used stack space)             │   Local variables, function
│  (actual task data)             │   call frames, etc.
│                                 │
├─────────────────────────────────┤ ← pxTopOfStack (when task
│  R4  (saved by PendSV)          │   is NOT running)
│  R5                             │
│  R6                             │
│  R7                             │
│  R8                             │
│  R9                             │
│  R10                            │
│  R11                            │
├─────────────────────────────────┤ ← PSP when task is suspended
│  R0  (saved by hardware)        │   (This is what PSP points to
│  R1                             │    after exception entry)
│  R2                             │
│  R3                             │
│  R12                            │
│  LR                             │
│  PC                             │
│  xPSR                           │
└─────────────────────────────────┘
High Address (stack top)
```

## Linker Symbol Summary

| Symbol | Description | Typical Value |
|--------|-------------|---------------|
| `_estack` | Initial MSP (top of SRAM) | 0x20005000 |
| `_sdata` | Start of .data in SRAM | 0x20000000 |
| `_edata` | End of .data in SRAM | ~0x20000100 |
| `_sidata` | .data initializers in FLASH | ~0x08003000 |
| `_sbss` | Start of .bss in SRAM | ~0x20000100 |
| `_ebss` | End of .bss in SRAM | ~0x20000300 |
| `_heap_start` | Start of heap region | ~0x20000300 |
| `_heap_end` | End of heap region | ~0x20002300 |
| `_stack_start` | Bottom of MSP stack | 0x20004C00 |

## Memory Budget

```
Resource          Size      Notes
──────────────────────────────────────────────────
FLASH used       ~12 KB    Code + rodata + .data init
FLASH free       ~52 KB    Available for more code
SRAM .data        ~256 B   Initialized globals
SRAM .bss         ~512 B   Kernel lists, state vars
SRAM heap        8192 B    Task stacks + TCBs
SRAM MSP stack   1024 B    ISR execution
──────────────────────────────────────────────────
Total SRAM used  ~10 KB    50% of available 20KB
```

## Debugging Memory Issues

```gdb
# Check stack pointer alignment
p/x $msp
p/x $psp

# Dump heap free space
p xPortGetFreeHeapSize()
p xPortGetMinimumEverFreeHeapSize()

# Inspect a task's stack (when stopped in PendSV)
p *pxCurrentTCB
x/32x pxCurrentTCB->pxTopOfStack

# Check for stack overflow (look for corrupted fill pattern)
x/4x pxCurrentTCB->pxStack  # Should be 0xA5A5A5A5

# Memory map from linker symbols
p/x &_sdata
p/x &_edata
p/x &_sbss
p/x &_ebss
p/x &_estack
```
