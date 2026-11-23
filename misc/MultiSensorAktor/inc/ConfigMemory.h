/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef CONFIGMEMORY_H_
#define CONFIGMEMORY_H_

// Where the configuration of the I2C items is kept, segment 0x6000-0x6EFF of the product database outside of the
// user EEPROM (README.md, "Configuration memory"). app_main.cpp creates its backend, the host tests check the layout.

#define CONFIG_EXTENSION_START 0x6000
#define CONFIG_EXTENSION_SIZE 0xF00

// Flash variant: offset in the flash, 0xE100-0xEFFF, where the MemMapper of earlier versions kept its pages
#define CONFIG_EXTENSION_FLASH_OFFSET 0xE100

// SPI variant: chip address of the header of the segment, behind the user EEPROM (header at 0x0000)
#define CONFIG_EXTENSION_SPI_OFFSET 0x1000

#endif /* CONFIGMEMORY_H_ */
