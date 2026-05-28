# ARM Cortex-M3 Boot Process

## Overview

The Cortex-M3 boot sequence is fundamentally different from ARM7/ARM9 or
x86 architectures. It is designed for deterministic, fast startup without
firmware-level initialization of the instruction pipeline or memory system.

## Hardware Boot Sequence

```
┌─────────────────────────────────────────────────────────────┐
│                    POWER ON / RESET                          │
└───────────────────────────┬─────────────────────────────────┘
                            │
                            ▼
┌─────────────────────────────────────────────────────────────┐
│  1. CPU reads word at address 0x00000000                     │
│     → Loaded into MSP (Main Stack Pointer)                   │
│     (On STM32, FLASH at 0x08000000 is aliased to 0x00000000)│
└───────────────────────────┬─────────────────────────────────┘
                            │
                            ▼
┌─────────────────────────────────────────────────────────────┐
│  2. CPU reads word at address 0x00000004                     │
│     → Loaded into PC (bit[0] indicates Thumb state)          │
│     This is the Reset_Handler address                        │
└───────────────────────────┬─────────────────────────────────┘
                            │
                            ▼
┌─────────────────────────────────────────────────────────────┐
│  3. CPU begins executing Reset_Handler                       │
│     - Thread mode, Privileged, using MSP                     │
│     - All interrupts masked (but PRIMASK=0, no NVIC enables) │
└───────────────────────────┬─────────────────────────────────┘
                            │
                            ▼
┌─────────────────────────────────────────────────────────────┐
│  4. Reset_Handler: Copy .data from FLASH to SRAM             │
│     Source: _sidata (FLASH load address)                     │
│     Dest:   _sdata to _edata (SRAM runtime address)          │
└───────────────────────────┬─────────────────────────────────┘
                            │
                            ▼
┌─────────────────────────────────────────────────────────────┐
│  5. Reset_Handler: Zero .bss section in SRAM                 │
│     Range: _sbss to _ebss                                    │
│     C standard requires uninitialized globals start at 0     │
└───────────────────────────┬─────────────────────────────────┘
                            │
                            ▼
┌─────────────────────────────────────────────────────────────┐
│  6. Reset_Handler: Call SystemInit()                          │
│     - Configure Flash wait states                            │
│     - Set up PLL (HSI → 72 MHz SYSCLK)                      │
│     - Configure bus prescalers (AHB, APB1, APB2)             │
│     - Enable peripheral clocks                               │
│     - Set exception priorities                               │
└───────────────────────────┬─────────────────────────────────┘
                            │
                            ▼
┌─────────────────────────────────────────────────────────────┐
│  7. Reset_Handler: Branch to main()                          │
│     - Initialize drivers (UART, fault handlers)              │
│     - Create FreeRTOS tasks                                  │
│     - Call vTaskStartScheduler()                             │
└───────────────────────────┬─────────────────────────────────┘
                            │
                            ▼
┌─────────────────────────────────────────────────────────────┐
│  8. Scheduler Start (xPortStartScheduler)                    │
│     - Set PendSV/SysTick to lowest priority                  │
│     - Configure SysTick for 1ms tick                         │
│     - Trigger SVC #0 to launch first task                    │
└───────────────────────────┬─────────────────────────────────┘
                            │
                            ▼
┌─────────────────────────────────────────────────────────────┐
│  9. SVC Handler (vPortSVCHandler)                            │
│     - Load first task's stack from TCB                       │
│     - Restore R4-R11 from stack                              │
│     - Set PSP, switch to Thread mode + PSP                   │
│     - EXC_RETURN pops hardware frame → first task runs       │
└─────────────────────────────────────────────────────────────┘
```

## Key Differences from Traditional ARM Boot

| Feature | ARM7/ARM9 | Cortex-M3 |
|---------|-----------|-----------|
| Initial SP | Not automatic | Hardware loads from vector[0] |
| Boot mode | ARM (32-bit) | Always Thumb-2 |
| Vector table | Branch instructions | Function pointers |
| MMU/MPU | Must configure MMU | MPU optional, no MMU |
| Caches | Must enable/configure | No cache (or tightly coupled) |

## Why Each Step Matters

### .data Copy
```c
int counter = 42;  // Lives in .data
```
This variable's value (42) must be in FLASH (non-volatile), but the variable
itself must be in SRAM (writable). The startup code bridges this gap.

### .bss Zeroing
```c
int total;  // Lives in .bss
```
The C standard guarantees this is zero at program start. Without explicit
zeroing, it would contain random SRAM power-on values.

### Stack Pointer Setup
The first word of the vector table becomes MSP. This means the stack is
usable immediately in Reset_Handler without any software configuration.
This is a key Cortex-M design decision that simplifies boot code.

## Vector Table Structure

```
Address     Content              Description
────────────────────────────────────────────────
0x00000000  Initial MSP value    Loaded into MSP by hardware
0x00000004  Reset_Handler        First instruction to execute
0x00000008  NMI_Handler          Non-maskable interrupt
0x0000000C  HardFault_Handler    All faults escalate here
0x00000010  MemManage_Handler    MPU violation
0x00000014  BusFault_Handler     Bus error
0x00000018  UsageFault_Handler   Undefined instruction, etc.
0x0000001C  Reserved
0x00000020  Reserved
0x00000024  Reserved
0x00000028  Reserved
0x0000002C  SVC_Handler          Supervisor call (scheduler start)
0x00000030  DebugMon_Handler     Debug monitor
0x00000034  Reserved
0x00000038  PendSV_Handler       Context switch mechanism
0x0000003C  SysTick_Handler      System tick timer
0x00000040  IRQ0_Handler         First peripheral interrupt
...
```

## Debugging the Boot Process

Use GDB to verify each stage:

```gdb
# Break at the very beginning
break Reset_Handler
continue

# Verify .data was copied correctly
print counter  # Should show initial value

# Check .bss is zeroed
print total    # Should be 0

# Verify SystemInit ran
print SystemCoreClock  # Should be 72000000

# Watch the scheduler start
break xPortStartScheduler
continue
info registers  # MSP should be at top of SRAM
```
