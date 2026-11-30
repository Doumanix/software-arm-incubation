/*
 * Linker script of the MCUXpresso build configurations "Flashstart 0x3000" (own start-up code,
 * behind the bootloader). Memory layout as before: flash 0x3000 up to 0xEA00 (MemMapper from 0xEA00),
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
    MFlash64 (rx) : ORIGIN = 0x3000, LENGTH = 0xBA00
    RamLoc8 (rwx) : ORIGIN = 0x100000D4, LENGTH = 0x1F2C
}

      /* Define a symbol for the top of each memory region */
      __base_MFlash64 = 0x3000; /* MFlash64 */
      __base_Flash = 0x3000; /* Flash */
      __top_MFlash64 = 0x3000 + 0xBA00;
      __top_Flash = 0x3000 + 0xBA00;
      __base_RamLoc8 = 0x100000D4; /* RamLoc8 */
      __base_RAM = 0x100000D4; /* RAM */
      __top_RamLoc8 = 0x100000D4 + 0x1F2C;
      __top_RAM = 0x100000D4 + 0x1F2C;

/* Stack reserve, _sbrk() keeps the heap below __StackTop - __StackSize. 2 KB as the CMake build. */
__StackSize = 0x800;

/* Path relative to the build directory actuators/outputs/out-cs-bim112/<configuration> */
INCLUDE ../../../../software-arm-lib/lpc11xx/lpc11xx_app_sections.ld
