# Debugging Guide - GDB with QEMU

## Quick Start

### Terminal 1: Start QEMU with GDB server
```bash
./scripts/run_qemu.sh --debug
```

### Terminal 2: Connect GDB
```bash
./scripts/debug_gdb.sh
# Or manually:
arm-none-eabi-gdb build/firmware.elf -ex "target remote :1234"
```

## Essential GDB Commands for Embedded

### Register Inspection
```gdb
info registers          # All general-purpose registers
info registers sp lr pc # Specific registers
p/x $psp               # Process Stack Pointer (task stack)
p/x $msp               # Main Stack Pointer (handler stack)
p/x $lr                # Link Register (return address or EXC_RETURN)
p/x $pc                # Program Counter
p/x $xpsr              # Program Status Register
p/x $control           # CONTROL register (stack selection, privilege)
p/x $basepri           # BASEPRI (interrupt masking level)
p/x $primask           # PRIMASK (global interrupt disable)
```

### Memory Examination
```gdb
# Dump 32 words from PSP (task stack)
x/32x $psp

# Dump vector table (first 16 entries)
x/16x 0x08000000

# Examine SysTick registers
x/4x 0xE000E010

# Examine NVIC pending registers
x/8x 0xE000E200

# Examine SCB (System Control Block)
x/16x 0xE000ED00

# Read specific peripheral register
x/x 0x40013800    # USART1_SR
```

### FreeRTOS State Inspection
```gdb
# Current running task
p *pxCurrentTCB
p pxCurrentTCB->pcTaskName
p pxCurrentTCB->uxPriority
p/x pxCurrentTCB->pxTopOfStack

# Tick count
p xTickCount

# Scheduler state
p xSchedulerRunning

# Ready list (check if tasks are ready at each priority)
p pxReadyTasksLists[0].uxNumberOfItems   # Priority 0 (idle)
p pxReadyTasksLists[1].uxNumberOfItems   # Priority 1
p pxReadyTasksLists[2].uxNumberOfItems   # Priority 2
p pxReadyTasksLists[3].uxNumberOfItems   # Priority 3
p pxReadyTasksLists[4].uxNumberOfItems   # Priority 4

# Heap state
p xPortGetFreeHeapSize()
p xPortGetMinimumEverFreeHeapSize()
```

## Debugging Scenarios

### 1. Verify Boot Sequence
```gdb
# Break at entry point
break Reset_Handler
continue

# Step through startup
stepi 10                    # Step through .data copy
p/x $r0                     # Should be _sdata
p/x $r1                     # Should be _edata

# Verify SystemInit
break SystemInit
continue
finish                      # Run to completion
p SystemCoreClock           # Should be 72000000
```

### 2. Verify Context Switch
```gdb
# Break on context switch
break xPortPendSVHandler
continue

# When hit, inspect outgoing task
p *pxCurrentTCB
p/x $psp                    # PSP before save
x/16x $psp                  # Stack contents

# Step past save, into scheduler
stepi 20
# After vTaskSwitchContext call:
p *pxCurrentTCB             # Should be different task now

# Step past restore
stepi 20
p/x $psp                    # New task's PSP
```

### 3. Verify First Task Launch
```gdb
break vPortSVCHandler
continue

# Inspect first task being loaded
p *pxCurrentTCB
p pxCurrentTCB->pcTaskName
x/16x pxCurrentTCB->pxTopOfStack

# Step through register restore
stepi 5
p/x $r4                     # Should be 0x04040404 (init pattern)
p/x $r11                    # Should be 0x11111111

# After bx lr (exception return)
stepi 3
p/x $pc                     # Should be task function address
p/x $psp                    # PSP now active
```

### 4. Debug Hard Fault
```gdb
# Break on fault
break HardFault_Handler
continue

# When hit:
# Determine which stack was active
p/x $lr                     # EXC_RETURN value
# If bit 2 set: PSP was active (task fault)
# If bit 2 clear: MSP was active (handler fault)

# Get faulting PC from exception frame
x/8x $psp                  # If task fault
# OR
x/8x $msp                  # If handler fault
# Frame[6] = PC that caused fault

# Read fault registers
x/x 0xE000ED28             # CFSR (Configurable Fault Status)
x/x 0xE000ED2C             # HFSR (Hard Fault Status)
x/x 0xE000ED34             # MMFAR (MemManage Address)
x/x 0xE000ED38             # BFAR (Bus Fault Address)
```

### 5. Monitor Task Scheduling
```gdb
# Set watchpoint on task switch
watch pxCurrentTCB
continue

# Each time it stops, print which task is now running
p pxCurrentTCB->pcTaskName
p xTickCount
continue
# Repeat to observe scheduling pattern
```

### 6. Detect Stack Overflow
```gdb
# Check a task's stack fill pattern
# Find the task's TCB (e.g., LED task)
p *pxCurrentTCB
p/x pxCurrentTCB->pxStack

# Check bottom of stack (should be 0xA5A5A5A5 fill)
x/4x pxCurrentTCB->pxStack
# If NOT 0xA5A5A5A5, stack overflowed!

# High water mark (how close to overflow)
# Count 0xA5 bytes from stack bottom
```

## Custom GDB Commands

Add these to `~/.gdbinit` for convenience:

```gdb
# Print current FreeRTOS task info
define task-info
    printf "Task: %s\n", pxCurrentTCB->pcTaskName
    printf "Priority: %d\n", pxCurrentTCB->uxPriority
    printf "Stack Top: 0x%08x\n", pxCurrentTCB->pxTopOfStack
    printf "Stack Base: 0x%08x\n", pxCurrentTCB->pxStack
    printf "Tick: %d\n", xTickCount
end

# Dump exception frame from PSP
define dump-frame
    set $frame = (uint32_t *)$psp
    printf "R0   = 0x%08x\n", $frame[0]
    printf "R1   = 0x%08x\n", $frame[1]
    printf "R2   = 0x%08x\n", $frame[2]
    printf "R3   = 0x%08x\n", $frame[3]
    printf "R12  = 0x%08x\n", $frame[4]
    printf "LR   = 0x%08x\n", $frame[5]
    printf "PC   = 0x%08x\n", $frame[6]
    printf "xPSR = 0x%08x\n", $frame[7]
end

# Show all ready tasks
define ready-tasks
    set $i = 0
    while $i < 8
        if pxReadyTasksLists[$i].uxNumberOfItems > 0
            printf "Priority %d: %d task(s)\n", $i, pxReadyTasksLists[$i].uxNumberOfItems
        end
        set $i = $i + 1
    end
end
```

## QEMU-Specific Tips

### Enable Trace Logging
```bash
# Log all interrupts
qemu-system-arm ... -d int -D qemu_int.log

# Log CPU state changes
qemu-system-arm ... -d cpu,exec -D qemu_cpu.log

# Log in_asm (instructions being executed)
qemu-system-arm ... -d in_asm -D qemu_asm.log
```

### QEMU Monitor Commands
```
# Access QEMU monitor (Ctrl-A C in -nographic mode)
info registers          # CPU registers
info mtree              # Memory map
info qtree              # Device tree
xp /16x 0x08000000     # Physical memory dump
```

## Common Issues and Solutions

| Symptom | Likely Cause | Debug Steps |
|---------|-------------|-------------|
| Hangs at boot | Clock config wrong | Break at SystemInit, step through |
| HardFault immediately | Bad vector table | Check 0x08000000 alignment |
| HardFault on task start | Stack alignment | Verify 8-byte alignment in port.c |
| No UART output | GPIO/USART config | Check APB2ENR bits, BRR value |
| Tasks don't switch | PendSV priority wrong | Check SHPR3 register |
| Tick not firing | SysTick config | Read 0xE000E010 (CTRL), check TICKINT |
| Stack overflow | Stack too small | Increase stack in xTaskCreate |
