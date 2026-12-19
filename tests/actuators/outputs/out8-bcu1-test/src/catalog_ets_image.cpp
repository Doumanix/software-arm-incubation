/*
 *  catalog_ets_image.cpp - Scenarios of the out8 catalogue on the EEPROM images read after ETS downloads
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8_device.h"
#include "eeprom_image.h"
#include <string>
#include <vector>
#include "catch.hpp"

// Source D: Jung 2138.10 REG technical documentation (de_2138.10reg_td.pdf), pages as given per scenario.
// Each scenario repeats the steps and expectations of the catalogue scenario with the same number (catalog_timing.cpp,
// catalog_forced.cpp), but the device runs on the image of images/ that the test board held after the ETS download
// of the set. The group addresses come from the address and association tables of that image (2/0/n).

namespace
{
    EepromImage etsImage(const char* fileName)
    {
        return loadEepromImage(HOST_TEST_SOURCE_DIR "/images/" + std::string(fileName));
    }
} // namespace

SCENARIO("T-01 ETS image - on delay - output 1 is on after 1.3 s", "[out8][katalog][T][ets-abbild]")
{
    // Source: D p. 298 (time = base * factor)
    GIVEN("the ETS image of set B and output 1 (on delay 1.3 s) is off")
    {
        Out8Device dev(etsImage("setB.eep.txt"));
        REQUIRE_FALSE(dev.on(1));

        WHEN("switching object 1 receives ON")
        {
            dev.receiveSwitching(1, 1);

            THEN("output 1 stays off and is on after 1.3 s")
            {
                REQUIRE_FALSE(dev.on(1));
                dev.advanceTime(1299);
                REQUIRE_FALSE(dev.on(1));
                dev.advanceTime(1);
                REQUIRE(dev.on(1));
            }
        }
    }
}

SCENARIO("T-11 ETS image - feedback 1 follows the switching of the output not the telegram",
         "[out8][katalog][T][ets-abbild]")
{
    // Source: D p. 295 (function diagram: feedback is taken behind the time function)
    GIVEN("the ETS image of set B and output 1 (on delay 1.3 s) is off")
    {
        Out8Device dev(etsImage("setB.eep.txt"));

        WHEN("switching object 1 receives ON")
        {
            dev.receiveSwitching(1, 1);

            THEN("feedback 1 is not sent before the output switches on")
            {
                dev.advanceTime(1299);
                REQUIRE(dev.sentFeedback(1).empty());
            }

            AND_WHEN("the output switches on after 1.3 s")
            {
                dev.advanceTime(1300);

                THEN("feedback 1 sends 1")
                {
                    REQUIRE(dev.sentFeedback(1) == std::vector<unsigned>{1});
                }
            }
        }
    }
}

SCENARIO("Z-07 ETS image - on delay runs while the output is forced off the output is on after the forced positioning "
         "ends",
         "[out8][katalog][Z][ets-abbild]")
{
    // Source: D p. 297, 300 (time function before forced positioning)
    GIVEN("the ETS image of set C3 and output 1 (on delay 1.3 s) is forced off")
    {
        Out8Device dev(etsImage("setC3.eep.txt"));
        dev.receiveAdditional(1, 0b10);
        REQUIRE_FALSE(dev.on(1));

        WHEN("switching object 1 receives ON and 1.3 s pass")
        {
            dev.receiveSwitching(1, 1);
            dev.advanceTime(1300);

            THEN("output 1 is off during the forced positioning")
            {
                REQUIRE_FALSE(dev.on(1));
            }

            AND_WHEN("forced positioning object 1 then receives 0b00")
            {
                dev.receiveAdditional(1, 0b00);

                THEN("output 1 is on")
                {
                    REQUIRE(dev.on(1));
                }
            }
        }
    }
}

SCENARIO("K-04 ETS image - OR with off delay - output 1 stays on for 1.3 s after OFF", "[out8][katalog][K][ets-abbild]")
{
    // Source: D p. 296 (function diagram: time function before the logic)
    GIVEN("the ETS image of set C5, output 1 (OR, off delay 1.3 s) is on by switching ON and logic object 1 is 0")
    {
        Out8Device dev(etsImage("setC5.eep.txt"));
        dev.receiveSwitching(1, 1);
        REQUIRE(dev.on(1));

        WHEN("switching object 1 receives OFF")
        {
            dev.receiveSwitching(1, 0);

            THEN("output 1 stays on until 1.3 s have passed and is off then")
            {
                REQUIRE(dev.on(1));
                dev.advanceTime(1299);
                REQUIRE(dev.on(1));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(1));
            }
        }
    }
}

SCENARIO("K-08 ETS image - OR with timed function - logic object 1 = 1 keeps output 1 on beyond the 2.6 s",
         "[out8][katalog][K][ets-abbild]")
{
    // Source: D p. 296 (function diagram: time function before the logic); assumption: the timed function only
    // sees the switching object, the logic works on its output
    GIVEN("the ETS image of set C6, output 1 (OR, timed function 2.6 s) is off and logic object 1 is 0")
    {
        Out8Device dev(etsImage("setC6.eep.txt"));
        REQUIRE_FALSE(dev.on(1));

        WHEN("switching object 1 receives ON, 1 s later logic object 1 = 1 and 4 s after the ON logic object 1 = 0")
        {
            dev.receiveSwitching(1, 1);

            THEN("output 1 stays on beyond the 2.6 s and is off only with logic object 1 = 0")
            {
                REQUIRE(dev.on(1));
                dev.advanceTime(999);
                REQUIRE(dev.on(1));
                dev.advanceTime(1); // 1 s after the ON
                dev.receiveAdditional(1, 1);
                REQUIRE(dev.on(1));
                dev.advanceTime(1599);
                REQUIRE(dev.on(1));
                dev.advanceTime(1); // 2.6 s after the ON
                REQUIRE(dev.on(1));
                dev.advanceTime(1);
                REQUIRE(dev.on(1));
                dev.advanceTime(1398);
                REQUIRE(dev.on(1));
                dev.advanceTime(1); // 4 s after the ON
                dev.receiveAdditional(1, 0);
                REQUIRE_FALSE(dev.on(1));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(1));
            }
        }
    }
}
