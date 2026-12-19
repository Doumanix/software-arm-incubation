/*
 *  eeprom_image_test.cpp - Host test of the EEPROM image text format of the common base
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "eeprom_image.h"
#include "test_app.h"
#include "scenario_device.h"
#include <sstream>
#include "catch.hpp"

namespace
{
    constexpr unsigned ImageStart = 0x100;

    /** Parses the text and returns the message of the format error. */
    std::string formatError(const std::string& text)
    {
        std::istringstream stream(text);
        try
        {
            parseEepromImage(stream, "broken");
        }
        catch (const std::runtime_error& error)
        {
            return error.what();
        }
        return "no error";
    }
} // namespace

SCENARIO("An EEPROM image is read from a text file", "[eeprom-image]")
{
    GIVEN("the text file of the EEPROM image of the test application")
    {
        const std::string fileName = HOST_TEST_SOURCE_DIR "/images/test-app.eep.txt";

        WHEN("it is loaded")
        {
            const EepromImage image = loadEepromImage(fileName);

            THEN("it holds the bytes of the image from 0x100")
            {
                CHECK(image.startAddress == ImageStart);
                CHECK(image.bytes == testAppEepromImage());
            }
        }
    }
}

SCENARIO("The group address of an object comes from the BCU1 tables of an image", "[eeprom-image]")
{
    GIVEN("the EEPROM image of the test application, object 0 on 1/0/1")
    {
        const EepromImage image = loadEepromImage(HOST_TEST_SOURCE_DIR "/images/test-app.eep.txt");

        THEN("object 0 has the group address 1/0/1 and object 1 none")
        {
            CHECK(bcu1GroupAddressOfObject(image, TemperatureObject) == groupAddress(1, 0, 1));
            CHECK(bcu1GroupAddressOfObject(image, TemperatureObject + 1) == 0);
        }
    }
}

SCENARIO("The group address of an object comes from the MASK0701 tables an image points to", "[eeprom-image]")
{
    GIVEN("a MASK0701 image whose association table lies at 0x4010, not behind the address table")
    {
        const EepromImage image = loadEepromImage(HOST_TEST_SOURCE_DIR "/images/mask0701-tables.eep.txt");

        THEN("object 0 has 1/0/1 and object 2 has 1/0/2, object 1 and the object with an index outside none")
        {
            CHECK(mask0701GroupAddressOfObject(image, 0) == groupAddress(1, 0, 1));
            CHECK(mask0701GroupAddressOfObject(image, 1) == 0);
            CHECK(mask0701GroupAddressOfObject(image, 2) == groupAddress(1, 0, 2));
            CHECK(mask0701GroupAddressOfObject(image, 3) == 0);
        }
    }
}

SCENARIO("A format error of an EEPROM image names the line", "[eeprom-image]")
{
    GIVEN("a comment and a valid first line")
    {
        const std::string head = "# source\n"
                                 "0100: 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f\n";

        THEN("a gap between two lines is an error")
        {
            CHECK(formatError(head + "0120: 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f\n") ==
                  "broken:3: address 0120: does not follow the previous line");
        }
        THEN("a byte that is no hex number is an error")
        {
            CHECK(formatError(head + "0110: 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0g\n") ==
                  "broken:3: expected a byte of 2 hex digits, found '0g'");
        }
        THEN("a line with 15 bytes before another line is an error")
        {
            CHECK(formatError(head + "0110: 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e\n"
                                     "011f: 00\n") == "broken:3: expected 16 bytes, found 15");
        }
        THEN("a last line with 6 bytes ends the image")
        {
            std::istringstream stream(head + "0110: 00 01 02 03 04 05\n");
            CHECK(parseEepromImage(stream, "short").bytes.size() == 16 + 6);
        }
        THEN("a line with 17 bytes is an error")
        {
            CHECK(formatError(head + "0110: 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f 10\n") ==
                  "broken:3: expected 16 bytes, found 17");
        }
        THEN("an address without the colon is an error")
        {
            CHECK(formatError(head + "0110 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f\n") ==
                  "broken:3: expected an address of 4 hex digits and ':', found '0110'");
        }
    }
    GIVEN("a text with comments only")
    {
        THEN("it is an error")
        {
            CHECK(formatError("# source\n\n") == "broken:2: no data line");
        }
    }
    GIVEN("a file that does not exist")
    {
        THEN("loading it is an error")
        {
            CHECK_THROWS_WITH(loadEepromImage("missing.eep.txt"), "missing.eep.txt: cannot open the file");
        }
    }
}
