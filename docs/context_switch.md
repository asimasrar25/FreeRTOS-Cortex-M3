# ARM Cortex-M3 Context Switching Internals

## Fundamental Concept

Context switching is the mechanism that allows multiple tasks to share a
single CPU. Each task has its own "context" - the complete set of register
values that define its execution state. To switch from Task A to Task B:

1. Save Task A's registers to its stack
2. Switch the stack pointer to Task B's stack
3. Restore Task B's registers from its stack
4. Resume Task B's execution

## Cortex-M3 Execution Modes

```
┌─────────────────────────────────────────────────────────┐
│                  Thread Mode                              │
│  - Used by application tasks                             │
│  - Uses PSP (Process Stack Pointer)                      │
│  - Can be Privileged or Unprivileged                     │
│  - Runs normal task code                                 │
└──────────────────────┬──────────────────────────────────┘
                       │ Exception Entry
                       ▼
┌─────────────────────────────────────────────────────────┐
│                  Handler Mode                             │
│  - Used for all exceptions and interrupts                │
│  - Always uses MSP (Main Stack Pointer)                  │
│  - Always Privileged                                     │
│  - Runs ISRs, PendSV, SysTick, SVC                      │
└─────────────────────────────────────────────────────────┘
```

## Why PendSV for Context Switching?

The key insight of FreeRTOS on Cortex-M is using PendSV at the LOWEST
priority for context switches:

```
Priority    Exception         Purpose
────────────────────────────────────────
Highest     Application ISRs  Handle hardware events
    ↓       SysTick           Tick the scheduler
    ↓       ...other ISRs...  
Lowest      PendSV            Context switch
```

**Benefits:**
- Context switch NEVER interrupts an ISR (no stack corruption)
- ISRs can safely request a switch (set PendSV pending), knowing it
  won't execute until ALL ISRs finish
- Hardware tail-chaining optimizes ISR → PendSV transitions

## Complete Context Switch Sequence

### Phase 1: SysTick Triggers Switch Request

```
┌─────────────────────────────────────────────────────────┐
│ Task A running (Thread mode, PSP)                        │
│                                                          │
│   SysTick interrupt fires                                │
│   → xTaskIncrementTick() returns pdTRUE (switch needed) │
│   → Set PENDSVSET bit in ICSR                            │
│   → SysTick returns                                      │
│                                                          │
│ PendSV now pending (lowest priority, executes next)      │
└─────────────────────────────────────────────────────────┘
```

### Phase 2: Hardware Exception Entry

```
Hardware automatically pushes to Task A's PSP:

    Task A's Stack (PSP)
    ┌─────────────────┐ ← PSP before exception
    │      xPSR       │ +28
    │       PC        │ +24  (where Task A will resume)
    │       LR        │ +20
    │       R12       │ +16
    │       R3        │ +12
    │       R2        │ +8
    │       R1        │ +4
    │       R0        │ +0   ← PSP after hardware push
    ├─────────────────┤
    │   (Task A's     │
    │    local vars)  │
    └─────────────────┘

    LR = 0xFFFFFFFD (EXC_RETURN: Thread mode, PSP)
    Now in Handler mode, using MSP
```

### Phase 3: PendSV Handler - Save Current Context

```asm
xPortPendSVHandler:
    mrs r0, psp              ; R0 = Task A's PSP (after hw push)
    
    ldr r3, =pxCurrentTCB    ; R3 = &pxCurrentTCB
    ldr r2, [r3]             ; R2 = pxCurrentTCB (Task A's TCB)
    
    stmdb r0!, {r4-r11}      ; Push R4-R11 onto Task A's stack
                             ; R0 decremented by 8 words
    
    str r0, [r2]             ; Save final PSP to TCB->pxTopOfStack
```

After software save:
```
    Task A's Stack (PSP)
    ┌─────────────────┐
    │      xPSR       │  ← Hardware frame (pushed by CPU)
    │       PC        │
    │       LR        │
    │       R12       │
    │       R3        │
    │       R2        │
    │       R1        │
    │       R0        │
    ├─────────────────┤
    │       R11       │  ← Software frame (pushed by PendSV)
    │       R10       │
    │       R9        │
    │       R8        │
    │       R7        │
    │       R6        │
    │       R5        │
    │       R4        │  ← pxCurrentTCB->pxTopOfStack points HERE
    └─────────────────┘
```

### Phase 4: Scheduler Selection

```asm
    stmdb sp!, {r3, r14}     ; Save R3, LR on MSP (need them after call)
    
    mov r0, #MAX_PRIO        ; Raise BASEPRI (protect critical section)
    msr basepri, r0
    
    bl vTaskSwitchContext     ; Select next task (updates pxCurrentTCB)
    
    mov r0, #0               ; Lower BASEPRI (re-enable interrupts)
    msr basepri, r0
    
    ldmia sp!, {r3, r14}     ; Restore R3, LR from MSP
```

`vTaskSwitchContext()` scans ready lists from highest priority down,
selects the next task, and updates `pxCurrentTCB` to point to it.

### Phase 5: Restore Next Task Context

```asm
    ldr r1, [r3]             ; R1 = new pxCurrentTCB (Task B)
    ldr r0, [r1]             ; R0 = Task B's pxTopOfStack
    
    ldmia r0!, {r4-r11}      ; Pop R4-R11 from Task B's stack
                             ; R0 advances past software frame
    
    msr psp, r0              ; Set PSP to Task B's hardware frame
    
    bx lr                    ; Exception return (LR = 0xFFFFFFFD)
```

### Phase 6: Hardware Exception Return

When `bx lr` executes with EXC_RETURN = 0xFFFFFFFD:

```
    Hardware automatically pops from Task B's PSP:
    
    R0, R1, R2, R3, R12, LR, PC, xPSR
    
    → CPU switches to Thread mode
    → CPU switches to using PSP
    → Execution resumes at Task B's saved PC
    → Task B runs as if it was never interrupted
```

## Register Responsibilities

```
┌──────────────┬─────────────────────────────────────────────┐
│ Register     │ Saved By                                     │
├──────────────┼─────────────────────────────────────────────┤
│ R0-R3, R12  │ Hardware (on exception entry/exit)            │
│ LR, PC, xPSR│ Hardware (on exception entry/exit)            │
│ R4-R11      │ Software (PendSV handler saves/restores)      │
│ MSP          │ Not task-specific (shared handler stack)      │
│ PSP          │ Saved in TCB->pxTopOfStack                   │
└──────────────┴─────────────────────────────────────────────┘
```

## First Task Launch (SVC Path)

The first task is special - there's no "previous context" to save:

```
vPortSVCHandler:
    ldr r3, =pxCurrentTCB     ; Get first task's TCB
    ldr r1, [r3]
    ldr r0, [r1]              ; Get its initialized stack
    
    ldmia r0!, {r4-r11}       ; Restore fake R4-R11 (init pattern)
    msr psp, r0               ; Set PSP to hardware frame
    
    mov r0, #0
    msr basepri, r0           ; Unmask interrupts
    
    orr r14, #0xd             ; LR = 0xFFFFFFFD
    bx r14                    ; "Return" to first task
```

## Timing Analysis

Context switch duration on Cortex-M3 at 72 MHz:

| Phase | Cycles | Time |
|-------|--------|------|
| Hardware push (8 regs) | 12 | 167 ns |
| Software save (8 regs) | 9 | 125 ns |
| Scheduler (typical) | ~50 | 694 ns |
| Software restore (8 regs) | 9 | 125 ns |
| Hardware pop (8 regs) | 12 | 167 ns |
| **Total** | **~92** | **~1.3 µs** |

## Debugging Context Switches

```gdb
# Break on context switch
break xPortPendSVHandler

# When stopped in PendSV, inspect:
p/x $psp              # Current task's PSP
p *pxCurrentTCB       # Current task TCB
x/16x $psp           # Stack contents (R4-R11 + hw frame)

# After vTaskSwitchContext:
p *pxCurrentTCB       # New task TCB (should be different)

# Verify register restore
info registers        # After bx lr, should be in new task
```
