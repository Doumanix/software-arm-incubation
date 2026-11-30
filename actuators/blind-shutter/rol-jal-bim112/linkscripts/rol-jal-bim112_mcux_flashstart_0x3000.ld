/*
 * Linker script of the MCUXpresso build configurations "Flashstart 0x3000" (own start-up code,
 * behind the bootloader). Memory layout: flash 0x3000 up to 0xEE00, RAM from 0x100000D4, the
 * bootloader copies the vector table (192 bytes) to the start of the RAM and expects the
 * BootloaderDescriptor (20 bytes) behind it. The flash from 0xEE00 holds
 * NonVolatileSetting AppNovSetting(0xEE00, 0x100) of src/app_main.cpp, the code must end below it.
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
    MFlash64 (rx) : ORIGIN = 0x3000, LENGTH = 0xBE00
    RamLoc8 (rwx) : ORIGIN = 0x100000D4, LENGTH = 0x1F2C
}

      /* Define a symbol for the top of each memory region */
      __base_MFlash64 = 0x3000; /* MFlash64 */
      __base_Flash = 0x3000; /* Flash */
      __top_MFlash64 = 0x3000 + 0xBE00;
      __top_Flash = 0x3000 + 0xBE00;
      __base_RamLoc8 = 0x100000D4; /* RamLoc8 */
      __base_RAM = 0x100000D4; /* RAM */
      __top_RamLoc8 = 0x100000D4 + 0x1F2C;
      __top_RAM = 0x100000D4 + 0x1F2C;

/* Stack reserve, _sbrk() keeps the heap below __StackTop - __StackSize. 2 KB as the CMake build. */
__StackSize = 0x800;

/* Path relative to the build directory actuators/blind-shutter/rol-jal-bim112/<configuration> */
INCLUDE ../../../../software-arm-lib/lpc11xx/lpc11xx_app_sections.ld
