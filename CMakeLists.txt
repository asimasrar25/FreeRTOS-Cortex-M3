cmake_minimum_required(VERSION 3.16)

# ARM Cortex-M3 Cross Compilation Setup
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)
set(CMAKE_OBJCOPY arm-none-eabi-objcopy)
set(CMAKE_SIZE arm-none-eabi-size)

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

project(freertos-cortexm3-port
    LANGUAGES C ASM
    VERSION 1.0.0
)

# CPU Flags
set(CPU_FLAGS "-mcpu=cortex-m3 -mthumb -mfloat-abi=soft")

# C Flags
set(CMAKE_C_FLAGS "${CPU_FLAGS} -std=c11 -Wall -Wextra -Wpedantic -Wno-unused-parameter")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -ffunction-sections -fdata-sections -fno-common -fno-builtin")
set(CMAKE_C_FLAGS_DEBUG "-g3 -gdwarf-2 -O0")
set(CMAKE_C_FLAGS_RELEASE "-Os -DNDEBUG")

# ASM Flags
set(CMAKE_ASM_FLAGS "${CPU_FLAGS} -x assembler-with-cpp -g3")

# Linker Flags
set(LINKER_SCRIPT ${CMAKE_SOURCE_DIR}/linker/stm32_flash.ld)
set(CMAKE_EXE_LINKER_FLAGS "${CPU_FLAGS} -T${LINKER_SCRIPT}")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--gc-sections")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-Map=${CMAKE_BINARY_DIR}/firmware.map")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--print-memory-usage")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --specs=nano.specs --specs=nosys.specs")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -nostartfiles -static")

# Include directories
include_directories(
    include
    kernel/FreeRTOS-Kernel/include
    kernel/portable/GCC/ARM_CM3
)

# Source files
set(SOURCES
    startup/vector_table.c
    startup/system_init.c
    kernel/FreeRTOS-Kernel/tasks.c
    kernel/FreeRTOS-Kernel/list.c
    kernel/FreeRTOS-Kernel/queue.c
    kernel/FreeRTOS-Kernel/heap_4.c
    kernel/portable/GCC/ARM_CM3/port.c
    drivers/systick.c
    drivers/uart.c
    drivers/interrupt.c
    app/main.c
    app/tasks.c
    app/demo_tasks.c
)

# Assembly sources
set(ASM_SOURCES
    startup/boot.s
    kernel/portable/GCC/ARM_CM3/portASM.s
)

# Build ELF
add_executable(firmware.elf ${SOURCES} ${ASM_SOURCES})

# Generate binary
add_custom_command(TARGET firmware.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary firmware.elf firmware.bin
    COMMENT "Generating firmware.bin"
)

# Print size
add_custom_command(TARGET firmware.elf POST_BUILD
    COMMAND ${CMAKE_SIZE} --format=berkeley firmware.elf
    COMMENT "Firmware size:"
)
