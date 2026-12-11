/*
 * Linker script of the MCUXpresso build configurations "Flashstart 0x3000" (own start-up code, behind the bootloader).
 * Flash 0x3000 up to 0xE000: MemMapper(0xe000, 0x1000) in src/app_main.cpp uses the sector before the UserEeprom.
 * RAM from 0x100000D4: the bootloader copies the vector table (192 bytes) to the start of the RAM
 * and expects the BootloaderDescriptor (20 bytes) behind it.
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
 * 1.25 KB instead of 2 KB (CMake) for the heap: the heap holds the sblib properties (MASK0701) and the items of
 * up to 35 ports. The reserve covers the deepest stack use: group telegram with the bus interrupt, and format()
 * at the first download into a fresh device; both need more than 1 KB.
 */
__StackSize = 0x500;

/* Path relative to the build directory misc/MultiSensorAktor/<configuration> */
INCLUDE ../../../software-arm-lib/lpc11xx/lpc11xx_app_sections.ld
