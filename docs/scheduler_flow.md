# FreeRTOS Scheduler Flow

## Scheduling Algorithm

FreeRTOS implements a **fixed-priority preemptive scheduler** with optional
**round-robin time slicing** for equal-priority tasks.

### Priority Rules

1. The highest-priority ready task ALWAYS runs
2. If multiple tasks share the highest priority, they time-slice (round-robin)
3. A task remains running until it blocks, yields, or is preempted
4. The idle task (priority 0) runs when nothing else is ready

### Ready List Architecture

```
pxReadyTasksLists[7]  ──→ (empty)
pxReadyTasksLists[6]  ──→ (empty)
pxReadyTasksLists[5]  ──→ (empty)
pxReadyTasksLists[4]  ──→ [PERIODIC] ──→ (back to list end)
pxReadyTasksLists[3]  ──→ [COUNTER] ──→ (back to list end)
pxReadyTasksLists[2]  ──→ [LED] ──→ (back to list end)
pxReadyTasksLists[1]  ──→ [MONITOR] ──→ (back to list end)
pxReadyTasksLists[0]  ──→ [IDLE] ──→ (back to list end)
```

## Scheduler Decision Points

The scheduler makes decisions at these moments:

```
┌────────────────────────────────────────────────────────────┐
│               SCHEDULING DECISION POINTS                    │
├────────────────────────────────────────────────────────────┤
│                                                            │
│  1. SysTick Tick (every 1 ms)                             │
│     → xTaskIncrementTick() checks:                        │
│       a. Any delayed tasks ready to wake?                  │
│       b. Time slice expired for current priority?          │
│     → If yes to either, pend PendSV                        │
│                                                            │
│  2. Task Yields (taskYIELD / portYIELD)                   │
│     → Voluntary context switch (cooperative behavior)      │
│     → Immediately pends PendSV                             │
│                                                            │
│  3. Task Blocks (vTaskDelay, xQueueReceive, etc.)         │
│     → Task moves from Ready list to Delayed/Blocked list   │
│     → Pends PendSV to switch to next ready task            │
│                                                            │
│  4. Task Unblocks (timeout expires, queue posted to)       │
│     → If unblocked task priority > current, pend PendSV   │
│                                                            │
│  5. Priority Change (vTaskPrioritySet)                    │
│     → If new priority > current task's, pend PendSV       │
│                                                            │
└────────────────────────────────────────────────────────────┘
```

## Tick Processing (xTaskIncrementTick)

```
xTaskIncrementTick():
    │
    ├── Increment xTickCount
    │
    ├── Check for tick counter overflow
    │   └── If overflow: swap pxDelayedTaskList ↔ pxOverflowDelayedTaskList
    │
    ├── Check delayed task list
    │   └── While head item's wake time <= current tick:
    │       ├── Remove from delayed list
    │       ├── Add to ready list
    │       └── If priority >= current task → need switch
    │
    ├── Check time slicing (if enabled)
    │   └── If more than one task at current priority level → need switch
    │
    └── Return: pdTRUE if switch needed, pdFALSE otherwise
```

## Task State Machine

```
                    xTaskCreate()
                         │
                         ▼
                    ┌─────────┐
            ┌──────│  READY  │◄──────────────────────┐
            │      └────┬────┘                        │
            │           │                             │
            │    Scheduler selects                    │
            │    (highest priority)                   │
            │           │                             │
            │           ▼                             │
            │      ┌─────────┐     vTaskDelay()      │
            │      │ RUNNING │──────────────────┐    │
            │      └────┬────┘                  │    │
            │           │                       ▼    │
            │    preempted by              ┌─────────┐
            │    higher priority           │ BLOCKED │
            │           │                  └────┬────┘
            │           │                       │
            │           └───────────────────────┘
            │                timeout or event
            │
            │    vTaskSuspend()         vTaskResume()
            │           │                    │
            │           ▼                    │
            │      ┌───────────┐             │
            └─────►│ SUSPENDED │─────────────┘
                   └───────────┘
```

## Delayed Task List Management

FreeRTOS uses two delayed lists to handle tick counter overflow:

```
Tick count: 0 ──────────────────────────► 0xFFFFFFFF ──→ 0 (overflow)

pxDelayedTaskList:         Tasks waking BEFORE overflow
pxOverflowDelayedTaskList: Tasks waking AFTER overflow

On overflow: swap the two pointers

This avoids expensive comparison logic for detecting whether a
wake time has "already passed" due to counter wrapping.
```

## vTaskSwitchContext (The Scheduler Core)

```c
void vTaskSwitchContext(void)
{
    // 1. Check for stack overflow (debug mode)
    
    // 2. Find highest priority non-empty ready list
    //    Start from uxTopReadyPriority and scan down
    
    // 3. Get next task from that list (round-robin)
    //    listGET_OWNER_OF_NEXT_ENTRY advances the list index
    
    // 4. Update pxCurrentTCB to new task
}
```

The `uxTopReadyPriority` variable caches the highest priority that has ready
tasks, avoiding a full scan from priority 7 down every time.

## Example Execution Timeline

```
Time   Event                          Running    Ready
─────────────────────────────────────────────────────────────
0ms    Scheduler starts               PERIODIC   COUNTER, LED, MONITOR, IDLE
1ms    Tick                           PERIODIC   (no change - highest priority)
...
999ms  Tick                           PERIODIC   
1000ms PERIODIC blocks (DelayUntil)   COUNTER    LED, MONITOR, IDLE
1001ms Tick                           COUNTER
...
1249ms Tick                           COUNTER
1250ms COUNTER blocks (Delay 250)     LED        MONITOR, IDLE
1251ms Tick                           LED
...
1749ms Tick                           LED
1750ms LED blocks (DelayUntil 500)    MONITOR    IDLE
1751ms Tick                           MONITOR
...
2000ms PERIODIC unblocks (pri 4!)     PERIODIC   MONITOR, IDLE
       (preempts MONITOR)
```

## Preemption in Action

```
┌─────────────────────────────────────────────────────────┐
│  MONITOR task running (Priority 1)                       │
│                                                          │
│  ┌──── SysTick fires ────┐                              │
│  │ PERIODIC's delay       │                              │
│  │ expires (Priority 4)   │                              │
│  │                        │                              │
│  │ xTaskIncrementTick:    │                              │
│  │   wake PERIODIC        │                              │
│  │   pri 4 > pri 1       │                              │
│  │   → need switch!       │                              │
│  │   → pend PendSV        │                              │
│  └────────────────────────┘                              │
│                                                          │
│  ┌──── PendSV fires ─────┐                              │
│  │ Save MONITOR context   │                              │
│  │ vTaskSwitchContext:    │                              │
│  │   → selects PERIODIC   │                              │
│  │ Restore PERIODIC ctx   │                              │
│  └────────────────────────┘                              │
│                                                          │
│  PERIODIC task running (Priority 4)                      │
└─────────────────────────────────────────────────────────┘
```
