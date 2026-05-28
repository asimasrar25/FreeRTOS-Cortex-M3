# Cortex-M3 Interrupt and Exception Handling

## Exception Model Overview

The Cortex-M3 Nested Vectored Interrupt Controller (NVIC) provides:
- Deterministic interrupt latency (12 cycles to first instruction of handler)
- Hardware priority management with preemption
- Automatic context save/restore (8 registers)
- Tail-chaining optimization for back-to-back interrupts
- Late-arriving interrupt optimization

## Exception Types

```
┌──────────────────────────────────────────────────────────────┐
│ Exception#  Priority    Name            FreeRTOS Usage        │
├──────────────────────────────────────────────────────────────┤
│    1        -3 (fixed)  Reset           Entry point           │
│    2        -2 (fixed)  NMI             Not used              │
│    3        -1 (fixed)  HardFault       Crash diagnostics     │
│    4        configurable MemManage      Not used (escalates)  │
│    5        configurable BusFault       Not used (escalates)  │
│    6        configurable UsageFault     Not used (escalates)  │
│    7-10     --          Reserved        --                    │
│   11        configurable SVCall         First task launch     │
│   12        configurable DebugMon       Not used              │
│   13        --          Reserved        --                    │
│   14        LOWEST      PendSV          Context switching     │
│   15        LOWEST      SysTick         Scheduler tick        │
│   16+       configurable IRQ0-59        Peripheral interrupts │
└──────────────────────────────────────────────────────────────┘
```

## Interrupt Entry Sequence (Hardware)

When an exception is taken:

```
1. Finish current instruction (1-12 cycles for multi-cycle instructions)

2. Hardware stacking (12 cycles total):
   Push to ACTIVE stack (PSP if in Thread mode, MSP if in Handler):
   ┌─────────────────────────────────┐
   │ Stack grows DOWN                 │
   │                                  │
   │  [SP-4]  = xPSR                 │  ← Pushed first (highest addr)
   │  [SP-8]  = PC (return address)  │
   │  [SP-12] = LR                   │
   │  [SP-16] = R12                  │
   │  [SP-20] = R3                   │
   │  [SP-24] = R2                   │
   │  [SP-28] = R1                   │
   │  [SP-32] = R0                   │  ← SP after push (lowest addr)
   └─────────────────────────────────┘

3. Load vector from vector table:
   handler_addr = *(vector_table_base + exception_number * 4)

4. Set LR = EXC_RETURN (magic value indicating return mode)

5. Switch to Handler mode:
   - Use MSP
   - Privileged execution
   - IPSR = exception number

6. Begin executing handler at loaded address
```

## EXC_RETURN Values

The Link Register holds a special value during exception handlers:

```
Value          Meaning
────────────────────────────────────────────────────────────
0xFFFFFFF1    Return to Handler mode, use MSP
              (nested exception return)

0xFFFFFFF9    Return to Thread mode, use MSP
              (pre-OS or no PSP usage)

0xFFFFFFFD    Return to Thread mode, use PSP
              (FreeRTOS tasks - THIS IS WHAT WE USE)
────────────────────────────────────────────────────────────

Key bit fields:
  Bit 0: Reserved (always 1)
  Bit 1: Reserved (always 1)
  Bit 2: Stack pointer selection (0=MSP, 1=PSP)
  Bit 3: Mode (0=Handler, 1=Thread)
  Bits 4-31: All 1s (magic pattern)
```

## Interrupt Priority in FreeRTOS

```
Priority 0-4:  "Above FreeRTOS" - Never masked by BASEPRI
               These CAN preempt critical sections!
               MUST NOT call any FreeRTOS API.
               Use for ultra-low-latency ISRs (motor control, etc.)

               ┌──────────────────────────────────┐
               │  configMAX_SYSCALL_INTERRUPT_     │
               │  PRIORITY boundary (priority 5)   │
               └──────────────────────────────────┘

Priority 5-14: "FreeRTOS managed" - Masked during critical sections
               CAN call FromISR() API functions safely.
               Cannot preempt when BASEPRI is raised.
               Typical application ISRs go here.

Priority 15:   "Kernel level" - PendSV and SysTick
               Lowest priority ensures context switch never
               preempts application ISRs.
```

## Critical Section Implementation

```
Task Critical Section (portENTER_CRITICAL / portEXIT_CRITICAL):

    Entry:
        Raise BASEPRI to configMAX_SYSCALL_INTERRUPT_PRIORITY
        Increment uxCriticalNesting
        DSB + ISB barriers

    Exit:
        Decrement uxCriticalNesting
        If nesting == 0:
            Lower BASEPRI to 0 (unmask all)

ISR Critical Section (portSET_INTERRUPT_MASK_FROM_ISR):

    Entry:
        Save current BASEPRI
        Raise BASEPRI to configMAX_SYSCALL_INTERRUPT_PRIORITY
        Return saved value

    Exit:
        Restore saved BASEPRI value
```

## Tail-Chaining Optimization

```
Without tail-chaining:
    ISR_A runs → unstacking (12 cycles) → stacking (12 cycles) → ISR_B runs
    Total overhead: 24 cycles between handlers

With tail-chaining (hardware optimization):
    ISR_A runs → (6 cycle switch) → ISR_B runs
    Total overhead: 6 cycles between handlers

The Cortex-M3 automatically uses tail-chaining when:
    - An interrupt is pending when current handler finishes
    - The stacked frame can be reused (same stack, same mode)

This is why SysTick → PendSV is efficient:
    SysTick handler returns → PendSV immediately starts
    No full unstack/restack needed
```

## Late-Arriving Optimization

```
Scenario: ISR_A is pending, stacking begins. Before stacking completes,
higher-priority ISR_B arrives.

Without late-arriving:
    Complete stack for A → run A → unstack → stack for B → run B

With late-arriving (hardware):
    Stacking continues → fetch B's vector (not A's) → run B
    When B finishes → tail-chain to A (no restack needed)

Result: Higher-priority interrupt gets served faster.
```

## FreeRTOS Interrupt Flow Example

```
Normal operation (task running):

    ┌─ Task A executing (Thread mode, PSP) ─────────────────┐
    │                                                         │
    │  UART interrupt fires (Priority 8 - FreeRTOS managed)  │
    │  ┌──────────────────────────────────────────────────┐  │
    │  │ Hardware pushes R0-R3,R12,LR,PC,xPSR onto PSP   │  │
    │  │ Switch to Handler mode, MSP                       │  │
    │  │                                                    │  │
    │  │ USART1_IRQHandler:                                │  │
    │  │   read data register                              │  │
    │  │   xQueueSendFromISR(rxQueue, &data, &woken)      │  │
    │  │   portYIELD_FROM_ISR(woken)                       │  │
    │  │     → if woken: sets PENDSVSET                    │  │
    │  │                                                    │  │
    │  │ Handler returns (bx lr with 0xFFFFFFFD)           │  │
    │  └──────────────────────────────────────────────────┘  │
    │                                                         │
    │  PendSV pending! (if higher priority task was woken)   │
    │  ┌──────────────────────────────────────────────────┐  │
    │  │ Tail-chains into PendSV (no full unstack)         │  │
    │  │ PendSV: save Task A, select Task B, restore B     │  │
    │  │ Return to Task B (different PSP)                   │  │
    │  └──────────────────────────────────────────────────┘  │
    │                                                         │
    └─ Task B now executing ──────────────────────────────────┘
```

## Nested Interrupts

```
Cortex-M3 supports automatic nesting based on priority:

Task A running (Thread, PSP)
    │
    ▼ Timer IRQ (Priority 10) fires
┌─────────────────────────────────┐ Handler mode, MSP
│ Timer_IRQHandler executing...   │
│    │                            │
│    ▼ DMA IRQ (Priority 6) fires│ Higher priority!
│ ┌───────────────────────────┐   │
│ │ DMA_IRQHandler executing  │   │ Nested on MSP
│ │ (Timer context on MSP)    │   │
│ │ ...                       │   │
│ │ Returns (bx lr)           │   │
│ └───────────────────────────┘   │
│    │                            │
│    ▼ Timer resumes              │
│ ...                             │
│ Returns (bx lr)                 │
└─────────────────────────────────┘
    │
    ▼
Task A resumes (hardware pops from PSP)
```

## Priority Configuration Registers

```
System Handler Priority (SHP) registers at 0xE000ED18:

    SHP[0-3]:   Priority of exceptions 4-7
                (MemManage, BusFault, UsageFault, Reserved)
    SHP[4-7]:   Priority of exceptions 8-11
                (Reserved, Reserved, Reserved, SVCall)
    SHP[8-11]:  Priority of exceptions 12-15
                (DebugMon, Reserved, PendSV, SysTick)

    Our configuration:
        SHP[7]  = 0x00  (SVCall  = Priority 0, highest)
        SHP[10] = 0xF0  (PendSV  = Priority 15, lowest)
        SHP[11] = 0xF0  (SysTick = Priority 15, lowest)

NVIC Interrupt Priority (IP) registers at 0xE000E400:

    IP[0-239]:  Priority of IRQ 0-239
                Each is 8 bits, but only upper 4 bits implemented
                Write priority << 4 (e.g., priority 5 → write 0x50)
```

## Debugging Interrupts

```gdb
# Check which interrupts are enabled
x/4x 0xE000E100    # NVIC_ISER[0-3] (IRQ 0-127 enable)

# Check pending interrupts
x/4x 0xE000E200    # NVIC_ISPR[0-3] (IRQ 0-127 pending)

# Check active interrupts
x/4x 0xE000E300    # NVIC_IABR[0-3] (IRQ 0-127 active)

# Read ICSR to see pending system exceptions
x/x 0xE000ED04     # ICSR (PendSV/SysTick pending bits)

# Read SysTick state
x/4x 0xE000E010    # CTRL, LOAD, VAL, CALIB

# Check exception priorities
x/12x 0xE000ED18   # SHP[0-11]
```
