# ============================================================================
# FreeRTOS Cortex-M3 Port - Build System
#
# Target:    STM32F103C8T6 (ARM Cortex-M3)
# Toolchain: arm-none-eabi-gcc
# Output:    firmware.elf, firmware.bin, firmware.map
#
# Usage:
#   make          - Build the firmware
#   make clean    - Remove build artifacts
#   make flash    - Program via OpenOCD (real hardware)
#   make qemu     - Run in QEMU emulator
#   make debug    - Launch QEMU with GDB server
#   make gdb      - Connect GDB to running QEMU instance
#   make size     - Show memory usage summary
#   make disasm   - Generate disassembly listing
# ============================================================================

# Toolchain Configuration
CROSS_COMPILE ?= arm-none-eabi-
CC      = $(CROSS_COMPILE)gcc
AS      = $(CROSS_COMPILE)gcc
LD      = $(CROSS_COMPILE)gcc
OBJCOPY = $(CROSS_COMPILE)objcopy
OBJDUMP = $(CROSS_COMPILE)objdump
SIZE    = $(CROSS_COMPILE)size
GDB     = $(CROSS_COMPILE)gdb

# Project Structure
PROJECT   = firmware
BUILD_DIR = build

# Source Directories
STARTUP_DIR = startup
KERNEL_DIR  = kernel/FreeRTOS-Kernel
PORT_DIR    = kernel/portable/GCC/ARM_CM3
DRIVER_DIR  = drivers
APP_DIR     = app

# Include Paths
INCLUDES  = -Iinclude
INCLUDES += -Ikernel/FreeRTOS-Kernel/include
INCLUDES += -Ikernel/portable/GCC/ARM_CM3

# Linker Script
LDSCRIPT = linker/stm32_flash.ld

# ============================================================================
# Source Files
# ============================================================================

# Startup and system initialization
C_SOURCES  = $(STARTUP_DIR)/vector_table.c
C_SOURCES += $(STARTUP_DIR)/system_init.c

# FreeRTOS Kernel
C_SOURCES += $(KERNEL_DIR)/tasks.c
C_SOURCES += $(KERNEL_DIR)/list.c
C_SOURCES += $(KERNEL_DIR)/queue.c
C_SOURCES += $(KERNEL_DIR)/heap_4.c

# FreeRTOS Port Layer
C_SOURCES += $(PORT_DIR)/port.c

# Drivers
C_SOURCES += $(DRIVER_DIR)/systick.c
C_SOURCES += $(DRIVER_DIR)/uart.c
C_SOURCES += $(DRIVER_DIR)/interrupt.c

# Application
C_SOURCES += $(APP_DIR)/main.c
C_SOURCES += $(APP_DIR)/tasks.c
C_SOURCES += $(APP_DIR)/demo_tasks.c

# Assembly Sources
ASM_SOURCES  = $(STARTUP_DIR)/boot.s
ASM_SOURCES += $(PORT_DIR)/portASM.s

# ============================================================================
# Compiler Flags
# ============================================================================

# CPU-specific flags for Cortex-M3
CPU_FLAGS  = -mcpu=cortex-m3    # Target Cortex-M3 core
CPU_FLAGS += -mthumb            # Generate Thumb-2 instructions
CPU_FLAGS += -mfloat-abi=soft   # Software floating point (no FPU)

# C language standard and warnings
CFLAGS  = $(CPU_FLAGS)
CFLAGS += -std=c11              # C11 standard
CFLAGS += -Wall                 # All standard warnings
CFLAGS += -Wextra              # Extra warnings
CFLAGS += -Wpedantic           # Strict ISO compliance warnings
CFLAGS += -Wno-unused-parameter # Suppress unused param warnings (FreeRTOS callbacks)
CFLAGS += -ffunction-sections   # Place each function in its own section
CFLAGS += -fdata-sections       # Place each data item in its own section
CFLAGS += -fno-common          # Don't merge uninitialized globals
CFLAGS += -fno-builtin         # Don't use compiler built-in functions
CFLAGS += $(INCLUDES)

# Debug build (default) - includes DWARF debug info for GDB
CFLAGS += -g3 -gdwarf-2        # Maximum debug info
CFLAGS += -O0                   # No optimization (easier debugging)

# Release build (uncomment for production)
# CFLAGS += -Os                 # Optimize for size
# CFLAGS += -DNDEBUG            # Disable assert()
# CFLAGS += -flto               # Link-time optimization

# Assembler Flags
ASFLAGS  = $(CPU_FLAGS)
ASFLAGS += -x assembler-with-cpp  # Allow C preprocessor in .s files
ASFLAGS += $(INCLUDES)
ASFLAGS += -g3                    # Debug info for assembly

# Linker Flags
LDFLAGS  = $(CPU_FLAGS)
LDFLAGS += -T$(LDSCRIPT)              # Use our linker script
LDFLAGS += -Wl,--gc-sections          # Remove unused sections (dead code elimination)
LDFLAGS += -Wl,-Map=$(BUILD_DIR)/$(PROJECT).map  # Generate linker map file
LDFLAGS += -Wl,--print-memory-usage   # Show memory usage summary
LDFLAGS += --specs=nano.specs         # Use newlib-nano (smaller C library)
LDFLAGS += --specs=nosys.specs        # No system calls (bare metal)
LDFLAGS += -nostartfiles              # Don't link default startup code
LDFLAGS += -static                    # Static linking only
LDFLAGS += -Wl,--no-warn-rwx-segments  # Suppress RWX segment warnings

# ============================================================================
# Object Files
# ============================================================================

# Convert source paths to object paths in build directory
C_OBJECTS   = $(addprefix $(BUILD_DIR)/, $(C_SOURCES:.c=.o))
ASM_OBJECTS = $(addprefix $(BUILD_DIR)/, $(ASM_SOURCES:.s=.o))
OBJECTS     = $(C_OBJECTS) $(ASM_OBJECTS)

# Dependency files for automatic header tracking
DEPS = $(OBJECTS:.o=.d)

# ============================================================================
# Build Rules
# ============================================================================

# Default target
all: $(BUILD_DIR)/$(PROJECT).elf $(BUILD_DIR)/$(PROJECT).bin size

# ELF file (linked firmware with debug symbols)
$(BUILD_DIR)/$(PROJECT).elf: $(OBJECTS)
	@echo "[LD]  $@"
	@$(LD) $(OBJECTS) $(LDFLAGS) -o $@

# Binary file (raw flash image, no debug info)
$(BUILD_DIR)/$(PROJECT).bin: $(BUILD_DIR)/$(PROJECT).elf
	@echo "[BIN] $@"
	@$(OBJCOPY) -O binary $< $@

# Compile C sources
$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	@echo "[CC]  $<"
	@$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

# Assemble ASM sources
$(BUILD_DIR)/%.o: %.s
	@mkdir -p $(dir $@)
	@echo "[AS]  $<"
	@$(AS) $(ASFLAGS) -c $< -o $@

# ============================================================================
# Utility Targets
# ============================================================================

# Print firmware size breakdown
size: $(BUILD_DIR)/$(PROJECT).elf
	@echo ""
	@echo "=== Firmware Size ==="
	@$(SIZE) --format=berkeley $<
	@echo ""

# Generate disassembly listing
disasm: $(BUILD_DIR)/$(PROJECT).elf
	@echo "[DISASM] $(BUILD_DIR)/$(PROJECT).lst"
	@$(OBJDUMP) -d -S -C $< > $(BUILD_DIR)/$(PROJECT).lst

# Clean build artifacts
clean:
	@echo "[CLEAN] $(BUILD_DIR)/"
	@rm -rf $(BUILD_DIR)

# ============================================================================
# QEMU Targets
# ============================================================================

# Run firmware in QEMU (no debug)
qemu: $(BUILD_DIR)/$(PROJECT).elf
	@echo "[QEMU] Running firmware..."
	qemu-system-arm \
		-machine lm3s6965evb \
		-cpu cortex-m3 \
		-nographic \
		-semihosting-config enable=on,target=native \
		-kernel $(BUILD_DIR)/$(PROJECT).elf

# Run QEMU with GDB server (waits for GDB connection)
debug: $(BUILD_DIR)/$(PROJECT).elf
	@echo "[QEMU] Waiting for GDB on port 1234..."
	qemu-system-arm \
		-machine lm3s6965evb \
		-cpu cortex-m3 \
		-nographic \
		-semihosting-config enable=on,target=native \
		-kernel $(BUILD_DIR)/$(PROJECT).elf \
		-S -gdb tcp::1234

# Connect GDB to QEMU
gdb: $(BUILD_DIR)/$(PROJECT).elf
	$(GDB) $(BUILD_DIR)/$(PROJECT).elf \
		-ex "target remote :1234" \
		-ex "load" \
		-ex "monitor reset halt" \
		-ex "break main" \
		-ex "continue"

# ============================================================================
# OpenOCD Targets (for real hardware)
# ============================================================================

flash: $(BUILD_DIR)/$(PROJECT).bin
	openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
		-c "program $(BUILD_DIR)/$(PROJECT).bin verify reset exit 0x08000000"

# ============================================================================
# Include dependency files (auto-generated by -MMD)
# ============================================================================
-include $(DEPS)

# Phony targets (not real files)
.PHONY: all clean size disasm qemu debug gdb flash
