/*
 *  in16_ets_image.cpp - The in16 application on the EEPROM images read after ETS downloads
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16.h"
#include "app_in.h"
#include "eeprom_image.h"
#include "scenario_device.h"
#include <cstdio>
#include <string>
#include <vector>
#include "catch.hpp"

// The images in images/ hold the user EEPROM 0x3f00-0x4905 of the LPC test module after the ETS download of a set of
// the in16 scenarios (file header: runs, device, ETS project, SHA-256). The ETS project links object k of set X to the
// group address 5/x/(k+1), x = 0 for set A up to 6 for set G; the objects are those of the ETS project per set.

namespace
{
    // User EEPROM of MASK0701 from 0x3f00 (sblib/inc/sblib/eib/userEepromMASK0701.h:25); the images end with the
    // parameter segment of the application M-0083_A-0030-20-78A0 (0x4400, 1286 bytes)
    constexpr uint32_t EEPROM_IMAGE_START = 0x3F00;
    constexpr uint32_t EEPROM_IMAGE_END = 0x4400 + 1286 - 1;

    // Application ID 00 83 00 30 20 of the ETS download: manufacturer 0x0083 (MDT), device type 0x0030, version 0x20
    constexpr int32_t MANUFACTURER_ID = 0x0083;
    constexpr int32_t DEVICE_TYPE = 0x0030;
    constexpr int32_t APPLICATION_VERSION = 0x20;

    constexpr uint32_t GROUP_MAIN = 5;

    // Set F: parameter "Logical object 3 A (external)" of logic 3 (P-6626, 0x4400 + offset 0x4B5) and its value
    // "inverted active" (ETS product database M-0083_A-0030-20)
    constexpr uint32_t LOGIC_3_EXTERNAL_3A = 0x48B5;
    constexpr uint8_t EXTERNAL_3A_INVERTED = 0x02;

    // Address and association table of the ETS images, as pointed to by 0x3f78 and 0x3f7a
    // (sblib/inc/sblib/eib/userEepromBCU2.h:260-261, 0x378/0x37A from 0x3f00); byte 0 is the number of entries, the
    // address table counts the own address (sblib/src/eib/com_objects.cpp:331, firstObjectAddr())
    constexpr uint32_t ADDRESS_TABLE = 0x4000;
    constexpr uint32_t ASSOCIATION_TABLE = 0x4201;

    /**
     * Starts the application on the image of the set and returns the linked objects whose group address in the image
     * is not 5/middle/(object + 1), one text per object. The application has to run after the start.
     */
    std::vector<std::string> wrongGroupAddresses(const std::string& imageFile, uint32_t middle,
                                                 const std::vector<uint32_t>& objects)
    {
        const EepromImage image = loadEepromImage(HOST_TEST_SOURCE_DIR "/images/" + imageFile);
        REQUIRE(image.startAddress == EEPROM_IMAGE_START);
        REQUIRE(image.bytes.size() == EEPROM_IMAGE_END - EEPROM_IMAGE_START + 1);

        ScenarioDevice device(&bcu);
        device.start(image.bytes, MANUFACTURER_ID, DEVICE_TYPE, APPLICATION_VERSION);
        CHECK(bcu.applicationRunning());

        std::vector<std::string> wrong;
        for (const uint32_t object : objects)
        {
            const uint16_t expected = groupAddress(GROUP_MAIN, middle, object + 1);
            const uint16_t actual = mask0701GroupAddressOfObject(image, object);
            if (actual != expected)
            {
                constexpr size_t TEXT_SIZE = 64;
                char text[TEXT_SIZE];
                std::snprintf(text, sizeof(text), "object %u: 0x%04X instead of 0x%04X", object, actual, expected);
                wrong.push_back(text);
            }
        }
        return wrong;
    }
} // namespace

SCENARIO_METHOD(In16TestFixture, "Set A of the ETS images runs with the group addresses of the ETS project",
                "[in16][ets-abbild]")
{
    GIVEN("the image read after the ETS download of set A (switch)")
    {
        THEN("the application runs and the 30 linked objects have their group addresses 5/0/(k+1)")
        {
            CHECK(wrongGroupAddresses("setA.eep.txt", 0,
                                      {0,  4,  5,  9,  10, 11, 14, 15, 16, 19, 20, 24, 25, 29, 30,
                                       34, 35, 39, 40, 44, 45, 49, 50, 54, 55, 59, 60, 64, 70, 74}) ==
                  std::vector<std::string>{});
        }
    }
}

SCENARIO_METHOD(In16TestFixture, "Set B of the ETS images runs with the group addresses of the ETS project",
                "[in16][ets-abbild]")
{
    GIVEN("the image read after the ETS download of set B (short/long, scene)")
    {
        THEN("the application runs and the 23 linked objects have their group addresses 5/1/(k+1)")
        {
            CHECK(wrongGroupAddresses("setB.eep.txt", 1,
                                      {0,  2,  4,  5,  6,  7,  8,  9,  10, 12, 14, 17,
                                       19, 20, 24, 27, 29, 32, 34, 37, 39, 70, 74}) == std::vector<std::string>{});
        }
    }
}

SCENARIO_METHOD(In16TestFixture, "Set C of the ETS images runs with the group addresses of the ETS project",
                "[in16][ets-abbild]")
{
    GIVEN("the image read from the flash after the ETS download of set C (dimming)")
    {
        THEN("the application runs and the 14 linked objects have their group addresses 5/2/(k+1)")
        {
            CHECK(wrongGroupAddresses("setC.eep.txt", 2, {0, 1, 4, 10, 11, 14, 20, 21, 22, 24, 25, 26, 27, 29}) ==
                  std::vector<std::string>{});
        }
    }
}

SCENARIO_METHOD(In16TestFixture, "Set D of the ETS images runs with the group addresses of the ETS project",
                "[in16][ets-abbild]")
{
    GIVEN("the image read after the ETS download of set D (blinds)")
    {
        THEN("the application runs and the 14 linked objects have their group addresses 5/3/(k+1)")
        {
            CHECK(wrongGroupAddresses("setD.eep.txt", 3, {0, 1, 4, 10, 11, 14, 20, 21, 22, 24, 25, 26, 27, 29}) ==
                  std::vector<std::string>{});
        }
    }
}

SCENARIO_METHOD(In16TestFixture, "Set E of the ETS images runs with the group addresses of the ETS project",
                "[in16][ets-abbild]")
{
    GIVEN("the image read after the ETS download of set E (counter)")
    {
        THEN("the application runs and the 15 linked objects have their group addresses 5/4/(k+1)")
        {
            CHECK(wrongGroupAddresses("setE.eep.txt", 4, {0, 3, 4, 5, 8, 9, 10, 13, 14, 15, 18, 19, 20, 23, 24}) ==
                  std::vector<std::string>{});
        }
    }
}

SCENARIO_METHOD(In16TestFixture, "Set F of the ETS images runs with the group addresses of the ETS project",
                "[in16][ets-abbild]")
{
    GIVEN("the image read after the ETS download of set F (logic)")
    {
        THEN("the application runs and the 21 linked objects have their group addresses 5/5/(k+1)")
        {
            CHECK(wrongGroupAddresses("setF.eep.txt", 5,
                                      {0, 4, 5, 9, 10, 14, 15, 19, 20, 24, 25, 29, 30, 34, 80, 82, 84, 85, 86, 88,
                                       91}) == std::vector<std::string>{});
        }

        THEN("logic 3 has its external input 3A inverted and the tables hold 21 group addresses and 21 links")
        {
            const EepromImage image = loadEepromImage(HOST_TEST_SOURCE_DIR "/images/setF.eep.txt");
            REQUIRE(image.startAddress == EEPROM_IMAGE_START);
            REQUIRE(image.bytes.size() == EEPROM_IMAGE_END - EEPROM_IMAGE_START + 1);
            CHECK(image.bytes[LOGIC_3_EXTERNAL_3A - EEPROM_IMAGE_START] == EXTERNAL_3A_INVERTED);
            CHECK(image.bytes[ADDRESS_TABLE - EEPROM_IMAGE_START] == 22);
            CHECK(image.bytes[ASSOCIATION_TABLE - EEPROM_IMAGE_START] == 21);
        }
    }
}

SCENARIO_METHOD(In16TestFixture, "Set G of the ETS images runs with the group addresses of the ETS project",
                "[in16][ets-abbild]")
{
    GIVEN("the image read after the ETS download of set G (start-up)")
    {
        THEN("the application runs and the 28 linked objects have their group addresses 5/6/(k+1)")
        {
            CHECK(wrongGroupAddresses("setG.eep.txt", 6,
                                      {0,  1,  4,  5,  6,  7,  8,  9,  10, 11, 12, 14, 15, 16,
                                       17, 19, 20, 24, 25, 29, 30, 34, 35, 39, 40, 44, 80, 82}) ==
                  std::vector<std::string>{});
        }
    }
}
