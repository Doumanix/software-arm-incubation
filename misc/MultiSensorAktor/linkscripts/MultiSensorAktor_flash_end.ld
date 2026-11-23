/*
 * Check of the MultiSensorAktor variant with the configuration in an SPI EEPROM or FRAM (MSA_USER_EEPROM, see
 * CMakeLists.txt): nothing of the configuration is in the flash, the application may use it up to its end at 0x10000.
 * CMake links this file after the generated linker script, so the check doesn't depend on the length of the memory
 * region MFlash64 there.
 */
ASSERT(__top_MFlash64 <= 0x10000, "MultiSensorAktor: the flash region ends behind 0x10000")
ASSERT(__data_load__ + SIZEOF(.data) <= 0x10000, "MultiSensorAktor: the image reaches behind 0x10000")
