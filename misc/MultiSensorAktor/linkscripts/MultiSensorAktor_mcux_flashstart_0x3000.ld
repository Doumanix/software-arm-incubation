/*
 * Linker script of the MCUXpresso build configurations "Flashstart 0x3000" (own start-up code, behind the bootloader).
 * Flash 0x3000 up to 0xE000: MemMapper(0xe000, 0x1000) in src/app_main.cpp uses the sector before the UserEeprom.
 * RAM from 0x100000D4 as linkscripts/memory.ldt: the bootloader copies 0xD4 bytes to the start of the RAM.
 * Stack reserve as sb_lpc11xx_firmware() in common/lpc11xx/lpc11xx_firmware.cmake.
 * Sections: common/lpc11xx/lpc11xx_app_sections.ld
 *
 * Copyright (c) 2026 Doumanix <doumanix@gmx.de>
 *
 * Copyright 2008-2013 Code Red Technologies Ltd,
 * Copyright 2013-2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

MEMORY
{
    /* Define each memory region */
    MFlash64 (rx) : ORIGIN = 0x3000, LENGTH = 0xB000
    RamLoc8 (rwx) : ORIGIN = 0x100000D4, LENGTH = 0x1F2C
}

      /* Define a symbol for the top of each memory region */
      __base_MFlash64 = 0x3000; /* MFlash64 */
      __base_Flash = 0x3000; /* Flash */
      __top_MFlash64 = 0x3000 + 0xB000;
      __top_Flash = 0x3000 + 0xB000;
      __base_RamLoc8 = 0x100000D4; /* RamLoc8 */
      __base_RAM = 0x100000D4; /* RAM */
      __top_RamLoc8 = 0x100000D4 + 0x1F2C;
      __top_RAM = 0x100000D4 + 0x1F2C;

/* Stack reserve, _sbrk() keeps the heap below __StackTop - __StackSize.
 * 1 KB instead of 2 KB (CMake) for the heap: sblib MASK0701 needs 4488 B, the items up to 3220 B with 35 ports.
 * Not measured on hardware. Static estimate from the machine code (main + 2 nested ISRs, indirect calls followed
 * 2 levels, not a strict bound): about 1.5 KB Release, 1.6 KB Debug, above 1 KB.
 * in16-bim112 measured max. 680 B with 1 KB.
 */
__StackSize = 0x400;

/* Path relative to the build directory misc/MultiSensorAktor/<configuration> */
INCLUDE ../../../common/lpc11xx/lpc11xx_app_sections.ld
