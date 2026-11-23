/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <ConfigMemory.h>

#include <sblib/eib/userEepromFlash.h>
#include <sblib/eib/userEepromMASK0701.h>
#include <sblib/eib/userEepromSpi.h>
#include <sblib/spi_eeprom.h>
#include <spi_eeprom_emulator.h>

#include <catch.hpp>

#include <vector>

namespace
{

using Data = std::vector<uint8_t>;

constexpr uint32_t USER_EEPROM_SIZE = UserEepromMASK0701::SIZE;
constexpr uint32_t SPI_DATA = UserEepromSpi::HEADER_SIZE; //!< chip address of the first byte behind a header

/** The configuration memory of the SPI variant as app_main.cpp creates it, after a reset */
struct SpiConfigMemory
{
    SpiConfigMemory(SpiEepromEmulator& chip, const SpiEepromType& type)
        : eeprom(chip, type), userEeprom(eeprom, USER_EEPROM_SIZE),
          extension(eeprom, CONFIG_EXTENSION_SIZE, CONFIG_EXTENSION_SPI_OFFSET)
    {
        userEeprom.begin();
        extension.begin();
    }

    SpiEeprom eeprom;
    UserEepromSpi userEeprom;
    UserEepromSpi extension;
};

Data pattern(const uint32_t size, const uint8_t seed)
{
    Data bytes(size);
    for (uint32_t i = 0; i < size; i++)
    {
        bytes[i] = static_cast<uint8_t>(i * 7 + seed);
    }
    return bytes;
}

Data readAll(const UserEepromBackend& backend, const uint32_t size)
{
    Data bytes(size);
    backend.read(0, bytes.data(), size);
    return bytes;
}

void checkChip(SpiEepromEmulator& chip, const SpiEepromType& type)
{
    // both ranges fit into the chip without overlap
    REQUIRE(SPI_DATA + USER_EEPROM_SIZE <= CONFIG_EXTENSION_SPI_OFFSET);
    REQUIRE(CONFIG_EXTENSION_SPI_OFFSET + SPI_DATA + CONFIG_EXTENSION_SIZE <= type.size);

    {
        SpiConfigMemory memory(chip, type);
        REQUIRE_FALSE(memory.userEeprom.failed());
        REQUIRE_FALSE(memory.extension.failed());
        REQUIRE(memory.userEeprom.formatted());
        REQUIRE(memory.extension.formatted());
        REQUIRE(readAll(memory.userEeprom, USER_EEPROM_SIZE) == Data(USER_EEPROM_SIZE, 0));
        REQUIRE(readAll(memory.extension, CONFIG_EXTENSION_SIZE) == Data(CONFIG_EXTENSION_SIZE, 0));

        const Data user = pattern(USER_EEPROM_SIZE, 1);
        const Data extension = pattern(CONFIG_EXTENSION_SIZE, 2);
        memory.userEeprom.write(0, user.data(), USER_EEPROM_SIZE);
        memory.extension.write(0, extension.data(), CONFIG_EXTENSION_SIZE);
        REQUIRE(memory.userEeprom.flush());
        REQUIRE(memory.extension.flush());
    }

    const Data chipUser(&chip.memory[SPI_DATA], &chip.memory[SPI_DATA + USER_EEPROM_SIZE]);
    REQUIRE(chipUser == pattern(USER_EEPROM_SIZE, 1));
    const uint32_t extensionData = CONFIG_EXTENSION_SPI_OFFSET + SPI_DATA;
    const Data chipExtension(&chip.memory[extensionData], &chip.memory[extensionData + CONFIG_EXTENSION_SIZE]);
    REQUIRE(chipExtension == pattern(CONFIG_EXTENSION_SIZE, 2));
    REQUIRE(chip.violations == 0);

    SpiConfigMemory rebooted(chip, type);
    REQUIRE(readAll(rebooted.userEeprom, USER_EEPROM_SIZE) == pattern(USER_EEPROM_SIZE, 1));
    REQUIRE(readAll(rebooted.extension, CONFIG_EXTENSION_SIZE) == pattern(CONFIG_EXTENSION_SIZE, 2));
}

} // namespace

TEST_CASE("Configuration in an SPI EEPROM: user EEPROM and I2C configuration side by side", "[ConfigMemory]")
{
    SpiEepromEmulator chip(SPI_EEPROM_M95512R, 50); // short write cycles keep the test fast
    checkChip(chip, SPI_EEPROM_M95512R);
}

TEST_CASE("Configuration in an SPI FRAM: user EEPROM and I2C configuration side by side", "[ConfigMemory]")
{
    SpiEepromEmulator chip = SpiEepromEmulator::mb85rs256b();
    checkChip(chip, SPI_FRAM_MB85RS256B);
}

TEST_CASE("Configuration in the flash: the I2C configuration ends before the user EEPROM", "[ConfigMemory]")
{
    constexpr uint32_t userEepromSector = 0xF000; // last sector of the 64 KB flash of the LPC1115
    constexpr uint32_t flashEnd = 0xE000;         // MSA_FLASH_END of CMakeLists.txt, the end of the code
    REQUIRE(CONFIG_EXTENSION_FLASH_OFFSET % FLASH_PAGE_SIZE == 0);
    REQUIRE(CONFIG_EXTENSION_FLASH_OFFSET >= flashEnd);
    REQUIRE(CONFIG_EXTENSION_FLASH_OFFSET + CONFIG_EXTENSION_SIZE <= userEepromSector);
}
