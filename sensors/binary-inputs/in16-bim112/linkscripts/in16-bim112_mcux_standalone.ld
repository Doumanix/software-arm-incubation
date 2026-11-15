/*
 * Linker script of the MCUXpresso build configurations with flash start 0x0 (own start-up code).
 * Memory layout and stack reserve as sb_lpc11xx_firmware() in common/lpc11xx/lpc11xx_firmware.cmake (flash end 0xF000).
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
    MFlash64 (rx) : ORIGIN = 0x0, LENGTH = 0xF000
    RamLoc8 (rwx) : ORIGIN = 0x10000000, LENGTH = 0x2000
}

      /* Define a symbol for the top of each memory region */
      __base_MFlash64 = 0x0; /* MFlash64 */
      __base_Flash = 0x0; /* Flash */
      __top_MFlash64 = 0x0 + 0xF000;
      __top_Flash = 0x0 + 0xF000;
      __base_RamLoc8 = 0x10000000; /* RamLoc8 */
      __base_RAM = 0x10000000; /* RAM */
      __top_RamLoc8 = 0x10000000 + 0x2000;
      __top_RAM = 0x10000000 + 0x2000;

/* Stack reserve, _sbrk() keeps the heap below __StackTop - __StackSize.
 * 1 KB instead of 2 KB (CMake) for the heap: sblib MASK0701 needs 4488 B, 16 channels and 4 logic blocks up to 1520 B.
 * Measured on the LPC test module (Debug, reserve 1 KB): stack max. 680 B, heap up to 6008 B, no overflow.
 */
__StackSize = 0x400;

/* Path relative to the build directory sensors/binary-inputs/in16-bim112/<configuration> */
INCLUDE ../../../../common/lpc11xx/lpc11xx_app_sections.ld
