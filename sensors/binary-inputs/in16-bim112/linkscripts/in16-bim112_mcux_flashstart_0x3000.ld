/*
 * Linker script of the MCUXpresso build configurations "Flashstart 0x3000" (own start-up code, behind the bootloader).
 * Flash 0x3000 up to 0xF000, RAM from 0x100000D4: the bootloader copies the vector table (192 bytes)
 * to the start of the RAM and expects the BootloaderDescriptor (20 bytes) behind it.
 * Stack reserve as sb_lpc11xx_firmware() in software-arm-lib/lpc11xx/lpc11xx_firmware.cmake.
 * Sections: software-arm-lib/lpc11xx/lpc11xx_app_sections.ld
 *
 * Copyright 2008-2013 Code Red Technologies Ltd,
 * Copyright 2013-2026 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

MEMORY
{
    /* Define each memory region */
    MFlash64 (rx) : ORIGIN = 0x3000, LENGTH = 0xC000
    RamLoc8 (rwx) : ORIGIN = 0x100000D4, LENGTH = 0x1F2C
}

      /* Define a symbol for the top of each memory region */
      __base_MFlash64 = 0x3000; /* MFlash64 */
      __base_Flash = 0x3000; /* Flash */
      __top_MFlash64 = 0x3000 + 0xC000;
      __top_Flash = 0x3000 + 0xC000;
      __base_RamLoc8 = 0x100000D4; /* RamLoc8 */
      __base_RAM = 0x100000D4; /* RAM */
      __top_RamLoc8 = 0x100000D4 + 0x1F2C;
      __top_RAM = 0x100000D4 + 0x1F2C;

/* Stack reserve, _sbrk() keeps the heap below __StackTop - __StackSize.
 * 1 KB instead of 2 KB (CMake) for the heap: sblib MASK0701 needs 4488 B, 16 channels and 4 logic blocks up to 1520 B.
 * Measured on the LPC test module (Debug, reserve 1 KB): stack max. 680 B, heap up to 6008 B, no overflow.
 */
__StackSize = 0x400;

/* Path relative to the build directory sensors/binary-inputs/in16-bim112/<configuration> */
INCLUDE ../../../../software-arm-lib/lpc11xx/lpc11xx_app_sections.ld
