#!/usr/bin/env python3
"""
flash_layout.py - Memory Layout Visualization Tool

Parses the linker map file (firmware.map) and ELF file to generate
a visual representation of the firmware's memory usage.

Usage:
    python3 scripts/flash_layout.py [build/firmware.map]

Output:
    - ASCII art memory map showing FLASH and SRAM usage
    - Section sizes and addresses
    - Fill percentage for each memory region
    - Task stack allocations (from heap)

This tool helps verify that:
    - Sections are placed correctly (vector table at 0x08000000)
    - No memory overlap between sections
    - Sufficient stack/heap space remains
    - Code isn't approaching flash limits
"""

import sys
import os
import re
from dataclasses import dataclass, field
from typing import List, Optional

# Memory region definitions for STM32F103C8T6
FLASH_ORIGIN = 0x08000000
FLASH_SIZE = 64 * 1024  # 64KB
SRAM_ORIGIN = 0x20000000
SRAM_SIZE = 20 * 1024   # 20KB


@dataclass
class Section:
    name: str
    address: int
    size: int
    region: str  # "FLASH" or "SRAM"


@dataclass
class MemoryRegion:
    name: str
    origin: int
    size: int
    used: int = 0
    sections: List[Section] = field(default_factory=list)

    @property
    def free(self) -> int:
        return self.size - self.used

    @property
    def percent_used(self) -> float:
        return (self.used / self.size) * 100 if self.size > 0 else 0


def parse_map_file(map_path: str) -> List[Section]:
    """Parse GNU linker map file to extract section information."""
    sections = []

    if not os.path.exists(map_path):
        print(f"Warning: Map file not found: {map_path}")
        print("Using estimated values. Run 'make' to generate the map file.")
        # Provide typical values for demonstration
        sections = [
            Section(".isr_vector", 0x08000000, 0x10C, "FLASH"),
            Section(".text", 0x0800010C, 0x2800, "FLASH"),
            Section(".rodata", 0x0800290C, 0x400, "FLASH"),
            Section(".data", 0x20000000, 0x100, "SRAM"),
            Section(".bss", 0x20000100, 0x200, "SRAM"),
            Section("._heap", 0x20000300, 0x2000, "SRAM"),
        ]
        return sections

    try:
        with open(map_path, 'r') as f:
            content = f.read()

        # Parse section addresses and sizes from the map file
        # Look for lines like: .text  0x08000100  0x1234
        section_pattern = re.compile(
            r'^(\.\w+)\s+(0x[0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+)',
            re.MULTILINE
        )

        for match in section_pattern.finditer(content):
            name = match.group(1)
            addr = int(match.group(2), 16)
            size = int(match.group(3), 16)

            if size == 0:
                continue

            if FLASH_ORIGIN <= addr < FLASH_ORIGIN + FLASH_SIZE:
                region = "FLASH"
            elif SRAM_ORIGIN <= addr < SRAM_ORIGIN + SRAM_SIZE:
                region = "SRAM"
            else:
                continue

            sections.append(Section(name, addr, size, region))

    except Exception as e:
        print(f"Error parsing map file: {e}")

    return sections


def draw_memory_bar(region: MemoryRegion, width: int = 60) -> str:
    """Generate ASCII art progress bar for memory usage."""
    filled = int((region.used / region.size) * width)
    bar = '█' * filled + '░' * (width - filled)
    return f"[{bar}] {region.percent_used:.1f}%"


def draw_memory_map(flash: MemoryRegion, sram: MemoryRegion) -> str:
    """Generate full ASCII memory map visualization."""
    lines = []

    lines.append("=" * 72)
    lines.append("  STM32F103C8T6 Memory Layout Visualization")
    lines.append("=" * 72)
    lines.append("")

    # FLASH region
    lines.append(f"  FLASH: 0x{flash.origin:08X} - 0x{flash.origin + flash.size - 1:08X} "
                 f"({flash.size // 1024}KB)")
    lines.append(f"  {draw_memory_bar(flash)}")
    lines.append(f"  Used: {flash.used} bytes ({flash.used // 1024}KB) | "
                 f"Free: {flash.free} bytes ({flash.free // 1024}KB)")
    lines.append("")

    # FLASH sections detail
    lines.append("  FLASH Sections:")
    lines.append("  " + "-" * 68)
    lines.append(f"  {'Section':<16} {'Address':<14} {'Size':<12} {'Description'}")
    lines.append("  " + "-" * 68)

    section_desc = {
        ".isr_vector": "Interrupt vector table",
        ".text": "Code (instructions)",
        ".rodata": "Read-only data (constants)",
        ".ARM": "Exception unwind tables",
        ".data_init": "Initial values for .data",
    }

    for sec in flash.sections:
        desc = section_desc.get(sec.name, "")
        lines.append(f"  {sec.name:<16} 0x{sec.address:08X}   {sec.size:<8} {desc}")

    lines.append("")
    lines.append("")

    # SRAM region
    lines.append(f"  SRAM:  0x{sram.origin:08X} - 0x{sram.origin + sram.size - 1:08X} "
                 f"({sram.size // 1024}KB)")
    lines.append(f"  {draw_memory_bar(sram)}")
    lines.append(f"  Used: {sram.used} bytes ({sram.used // 1024}KB) | "
                 f"Free: {sram.free} bytes ({sram.free // 1024}KB)")
    lines.append("")

    # SRAM sections detail
    lines.append("  SRAM Sections:")
    lines.append("  " + "-" * 68)
    lines.append(f"  {'Section':<16} {'Address':<14} {'Size':<12} {'Description'}")
    lines.append("  " + "-" * 68)

    section_desc_sram = {
        ".data": "Initialized global variables",
        ".bss": "Zero-initialized globals",
        "._heap": "Dynamic allocation (FreeRTOS tasks)",
    }

    for sec in sram.sections:
        desc = section_desc_sram.get(sec.name, "")
        lines.append(f"  {sec.name:<16} 0x{sec.address:08X}   {sec.size:<8} {desc}")

    lines.append("")
    lines.append("")

    # Stack layout visualization
    lines.append("  SRAM Memory Map (visual):")
    lines.append("  " + "-" * 50)
    lines.append(f"  0x{sram.origin:08X}  ┌──────────────────────────┐  LOW")
    lines.append(f"                  │  .data (initialized)     │")
    lines.append(f"                  ├──────────────────────────┤")
    lines.append(f"                  │  .bss (zeroed)           │")
    lines.append(f"                  ├──────────────────────────┤")
    lines.append(f"                  │  HEAP (FreeRTOS tasks)   │")
    lines.append(f"                  │   ↓ grows upward         │")
    lines.append(f"                  │                          │")
    lines.append(f"                  │   ↑ grows downward       │")
    lines.append(f"                  │  STACK (MSP - interrupts)│")
    lines.append(f"  0x{sram.origin + sram.size - 1:08X}  └──────────────────────────┘  HIGH")
    lines.append(f"                  ← _estack (Initial MSP)")
    lines.append("")

    # Task stack allocations (estimated from configMINIMAL_STACK_SIZE)
    lines.append("  FreeRTOS Task Stack Allocations (from heap):")
    lines.append("  " + "-" * 50)
    tasks = [
        ("IDLE", 128, 0),
        ("LED", 256, 2),
        ("COUNTER", 256, 3),
        ("MONITOR", 512, 1),
        ("PERIODIC", 256, 4),
    ]
    total_task_stack = 0
    for name, words, pri in tasks:
        size_bytes = words * 4
        total_task_stack += size_bytes
        lines.append(f"  {name:<12} {words:>4} words ({size_bytes:>5} bytes)  Priority {pri}")

    lines.append(f"  {'TOTAL':<12} {total_task_stack // 4:>4} words ({total_task_stack:>5} bytes)")
    lines.append("")

    lines.append("=" * 72)

    return "\n".join(lines)


def main():
    # Determine map file path
    if len(sys.argv) > 1:
        map_path = sys.argv[1]
    else:
        # Look in standard build directory
        script_dir = os.path.dirname(os.path.abspath(__file__))
        project_dir = os.path.dirname(script_dir)
        map_path = os.path.join(project_dir, "build", "firmware.map")

    # Parse sections from map file
    sections = parse_map_file(map_path)

    # Build memory regions
    flash = MemoryRegion("FLASH", FLASH_ORIGIN, FLASH_SIZE)
    sram = MemoryRegion("SRAM", SRAM_ORIGIN, SRAM_SIZE)

    for sec in sections:
        if sec.region == "FLASH":
            flash.sections.append(sec)
            flash.used += sec.size
        elif sec.region == "SRAM":
            sram.sections.append(sec)
            sram.used += sec.size

    # Account for MSP stack in SRAM (1KB from linker script)
    sram.used += 1024  # _stack_size

    # Sort sections by address
    flash.sections.sort(key=lambda s: s.address)
    sram.sections.sort(key=lambda s: s.address)

    # Generate and print visualization
    print(draw_memory_map(flash, sram))


if __name__ == "__main__":
    main()
