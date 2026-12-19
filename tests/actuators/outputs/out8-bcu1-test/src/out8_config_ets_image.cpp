/*
 *  out8_config_ets_image.cpp - Parameter sets of Out8Config against the EEPROM images read after ETS downloads
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8_device.h"
#include "eeprom_image.h"
#include <cstdio>
#include <string>
#include <vector>
#include "catch.hpp"

// The images in images/ were read from the test board after the ETS download of the set (file header: run, device,
// ETS project, SHA-256). Only the bits a parameter of the application sets are compared; the other bytes hold the
// group addresses of the ETS project (2/0/n instead of 1/0/n), the own address and what the device writes itself.

namespace
{
    constexpr unsigned EEPROM_IMAGE_START = 0x100;

    /** The bits of an EEPROM byte that the parameters of the set determine. */
    struct ParameterBits
    {
        uint16_t address;
        uint8_t mask;
    };

    // Masks of the expected bytes of the ETS download per set (notation address=value/mask,
    // application M-0004_A-2060-01-732A-O000A): only the bits of the mask are set by a parameter.
    constexpr ParameterBits SET_B_BITS[] = {
        {0x1DA, 0x7F}, {0x1DB, 0x7F}, {0x1DC, 0x7F}, {0x1DD, 0x7F}, {0x1DE, 0x7F}, {0x1DF, 0x7F}, {0x1E0, 0x7F},
        {0x1E1, 0x7F}, {0x1E2, 0x7F}, {0x1E3, 0x7F}, {0x1E4, 0x7F}, {0x1E5, 0x7F}, {0x1E6, 0x7F}, {0x1E7, 0x7F},
        {0x1E8, 0x7F}, {0x1E9, 0x7F}, {0x1EA, 0xFF}, {0x1EB, 0x38}, {0x1F2, 0xFF}, {0x1F3, 0xEF}, {0x1F4, 0xFF},
        {0x1F5, 0xFF}, {0x1F6, 0xFF}, {0x1F7, 0xFF}, {0x1F9, 0xF0}, {0x1FA, 0xFF}, {0x1FB, 0xFF}, {0x1FC, 0xFF},
        {0x1FD, 0x0F}};
    constexpr ParameterBits SET_C3_BITS[] = {
        {0x1D8, 0xFF}, {0x1D9, 0x0F}, {0x1DA, 0x7F}, {0x1DB, 0x7F}, {0x1DC, 0x7F}, {0x1DD, 0x7F}, {0x1DE, 0x7F},
        {0x1DF, 0x7F}, {0x1E0, 0x7F}, {0x1E1, 0x7F}, {0x1E2, 0x7F}, {0x1E3, 0x7F}, {0x1E4, 0x7F}, {0x1E5, 0x7F},
        {0x1E6, 0x7F}, {0x1E7, 0x7F}, {0x1E8, 0x7F}, {0x1E9, 0x7F}, {0x1EA, 0xFF}, {0x1ED, 0x3F}, {0x1EE, 0x0C},
        {0x1F0, 0x0F}, {0x1F1, 0x04}, {0x1F2, 0xFF}, {0x1F3, 0xEF}, {0x1F4, 0xFF}, {0x1F5, 0xFF}, {0x1F6, 0xFF},
        {0x1F7, 0xFF}, {0x1F9, 0xF0}, {0x1FA, 0xFF}, {0x1FB, 0xFF}, {0x1FC, 0xFF}, {0x1FD, 0x0F}};
    constexpr ParameterBits SET_C5_BITS[] = {
        {0x1D8, 0xFF}, {0x1DA, 0x7F}, {0x1DB, 0x7F}, {0x1DC, 0x7F}, {0x1DD, 0x7F}, {0x1DE, 0x7F}, {0x1DF, 0x7F},
        {0x1E0, 0x7F}, {0x1E1, 0x7F}, {0x1E2, 0x7F}, {0x1E3, 0x7F}, {0x1E4, 0x7F}, {0x1E5, 0x7F}, {0x1E6, 0x7F},
        {0x1E7, 0x7F}, {0x1E8, 0x7F}, {0x1E9, 0x7F}, {0x1EA, 0xFF}, {0x1ED, 0x0F}, {0x1EE, 0x0F}, {0x1F2, 0xFF},
        {0x1F3, 0xEF}, {0x1F4, 0xFF}, {0x1F5, 0xFF}, {0x1F6, 0xFF}, {0x1F7, 0xFF}, {0x1F9, 0xF0}, {0x1FA, 0xFF},
        {0x1FB, 0xFF}, {0x1FC, 0xFF}, {0x1FD, 0x0F}};
    constexpr ParameterBits SET_C6_BITS[] = {
        {0x1D8, 0xFF}, {0x1D9, 0x0F}, {0x1DA, 0x7F}, {0x1DB, 0x7F}, {0x1DC, 0x7F}, {0x1DD, 0x7F}, {0x1DE, 0x7F},
        {0x1DF, 0x7F}, {0x1E0, 0x7F}, {0x1E1, 0x7F}, {0x1E2, 0x7F}, {0x1E3, 0x7F}, {0x1E4, 0x7F}, {0x1E5, 0x7F},
        {0x1E6, 0x7F}, {0x1E7, 0x7F}, {0x1E8, 0x7F}, {0x1E9, 0x7F}, {0x1EA, 0xFF}, {0x1EB, 0x07}, {0x1ED, 0x3F},
        {0x1EE, 0x3F}, {0x1F2, 0xFF}, {0x1F3, 0xEF}, {0x1F4, 0xFF}, {0x1F5, 0xFF}, {0x1F6, 0xFF}, {0x1F7, 0xFF},
        {0x1F9, 0xF0}, {0x1FA, 0xFF}, {0x1FB, 0xFF}, {0x1FC, 0xFF}, {0x1FD, 0x0F}};

    /** The parameter bits in which the set differs from the ETS image, one text per byte. */
    template <size_t Count>
    std::vector<std::string> differentParameterBits(const Out8Config& config, const std::string& imageFile,
                                                    const ParameterBits (&bits)[Count])
    {
        const std::vector<uint8_t> code = config.eepromImage();
        const EepromImage ets = loadEepromImage(HOST_TEST_SOURCE_DIR "/images/" + imageFile);
        REQUIRE(ets.startAddress == EEPROM_IMAGE_START);
        REQUIRE(ets.bytes.size() == code.size());

        std::vector<std::string> differences;
        for (size_t i = 0; i < Count; i++)
        {
            const uint8_t codeBits = code[bits[i].address - EEPROM_IMAGE_START] & bits[i].mask;
            const uint8_t etsBits = ets.bytes[bits[i].address - EEPROM_IMAGE_START] & bits[i].mask;
            if (codeBits != etsBits)
            {
                constexpr size_t TEXT_SIZE = 64;
                char text[TEXT_SIZE];
                std::snprintf(text, sizeof(text), "0x%03X bits 0x%02X: code 0x%02X, ETS 0x%02X", bits[i].address,
                              codeBits ^ etsBits, codeBits, etsBits);
                differences.push_back(text);
            }
        }
        return differences;
    }
} // namespace

SCENARIO("Set B of Out8Config has the parameter bits of its ETS image", "[out8][ets-abbild]")
{
    GIVEN("set B and the image read after its ETS download")
    {
        THEN("all parameter bits are the same")
        {
            CHECK(differentParameterBits(Out8Config::setB(), "setB.eep.txt", SET_B_BITS) == std::vector<std::string>{});
        }
    }
}

SCENARIO("Set C3 of Out8Config has the parameter bits of its ETS image", "[out8][ets-abbild]")
{
    GIVEN("set C3 and the image read after its ETS download")
    {
        THEN("all parameter bits are the same")
        {
            CHECK(differentParameterBits(Out8Config::setC3(), "setC3.eep.txt", SET_C3_BITS) ==
                  std::vector<std::string>{});
        }
    }
}

SCENARIO("Set C5 of Out8Config has the parameter bits of its ETS image", "[out8][ets-abbild]")
{
    GIVEN("set C5 and the image read after its ETS download")
    {
        THEN("all parameter bits are the same")
        {
            CHECK(differentParameterBits(Out8Config::setC5(), "setC5.eep.txt", SET_C5_BITS) ==
                  std::vector<std::string>{});
        }
    }
}

SCENARIO("Set C6 of Out8Config has the parameter bits of its ETS image", "[out8][ets-abbild]")
{
    GIVEN("set C6 and the image read after its ETS download")
    {
        THEN("all parameter bits are the same")
        {
            CHECK(differentParameterBits(Out8Config::setC6(), "setC6.eep.txt", SET_C6_BITS) ==
                  std::vector<std::string>{});
        }
    }
}
