/*
 *  catalog_basic.cpp - Scenario catalogue out8, groups G (basic function) and R (feedback), parameter set A
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8_device.h"
#include "catch.hpp"

// Source D: Jung 2138.10 REG technical documentation (de_2138.10reg_td.pdf), catalogue pages as given per scenario.
// Numbers G-nn and R-nn are the scenario numbers of Szenariokatalog-out8.md.

SCENARIO("G-01 switching ON closes output 1", "[out8][katalog][G]")
{
    // Source: D p. 295
    GIVEN("set A and output 1 is off")
    {
        Out8Device dev(Out8Config::setA());
        REQUIRE_FALSE(dev.contactClosed(1));

        WHEN("switching object 1 receives ON")
        {
            dev.receiveSwitching(1, 1);

            THEN("output 1 is on")
            {
                REQUIRE(dev.contactClosed(1));
            }
        }
    }
}

SCENARIO("G-02 switching OFF opens output 1", "[out8][katalog][G]")
{
    // Source: D p. 295
    GIVEN("set A and output 1 is on")
    {
        Out8Device dev(Out8Config::setA());
        dev.receiveSwitching(1, 1);
        REQUIRE(dev.contactClosed(1));

        WHEN("switching object 1 receives OFF")
        {
            dev.receiveSwitching(1, 0);

            THEN("output 1 is off")
            {
                REQUIRE_FALSE(dev.contactClosed(1));
            }
        }
    }
}

SCENARIO("G-03 opener contact of output 2 is open on ON and closed on OFF", "[out8][katalog][G]")
{
    // Source: D p. 299 (parameter relay operation)
    GIVEN("set A with output 2 as opener")
    {
        Out8Device dev(Out8Config::setA());
        // Opener output 2 starts on after download (0x1F6), so it is switched off first
        dev.receiveSwitching(2, 0);
        REQUIRE(dev.contactClosed(2));

        WHEN("switching object 2 receives ON")
        {
            dev.receiveSwitching(2, 1);

            THEN("the contact of output 2 is open")
            {
                REQUIRE_FALSE(dev.contactClosed(2));
            }

            AND_WHEN("switching object 2 then receives OFF")
            {
                dev.receiveSwitching(2, 0);

                THEN("the contact of output 2 is closed")
                {
                    REQUIRE(dev.contactClosed(2));
                }
            }
        }
    }
}

SCENARIO("G-04 outputs 3 and 4 share the group address 1/0/3 output 4 also has 1/0/4", "[out8][katalog][G]")
{
    // Source: D p. 297 (32 assignments)
    GIVEN("set A and outputs 3 and 4 are off")
    {
        Out8Device dev(Out8Config::setA());
        REQUIRE_FALSE(dev.contactClosed(3));
        REQUIRE_FALSE(dev.contactClosed(4));

        WHEN("ON is received on 1/0/3")
        {
            dev.receiveOn(groupAddress(1, 0, 3), 1);

            THEN("outputs 3 and 4 are on")
            {
                REQUIRE(dev.contactClosed(3));
                REQUIRE(dev.contactClosed(4));
            }

            AND_WHEN("OFF is received on 1/0/4")
            {
                dev.receiveOn(groupAddress(1, 0, 4), 0);

                THEN("only output 4 is off")
                {
                    REQUIRE(dev.contactClosed(3));
                    REQUIRE_FALSE(dev.contactClosed(4));
                }
            }
        }
    }
}

SCENARIO("G-05 central address ON switches all outputs on", "[out8][katalog][G]")
{
    // Source: D p. 294. Only the end state is checked; the distance between the relays is a matter of stage 2.
    GIVEN("set A and all outputs are off")
    {
        Out8Device dev(Out8Config::setA());
        // Opener output 2 starts on after download (0x1F6), so it is switched off first
        dev.receiveSwitching(2, 0);
        REQUIRE(dev.onMask() == 0x00);

        WHEN("ON is received on the central address 1/0/30")
        {
            dev.receiveOn(centralAddress(), 1);

            THEN("all eight outputs are on")
            {
                REQUIRE(dev.onMask() == 0xFF);
            }
        }
    }
}

SCENARIO("G-06 central address OFF switches all outputs off", "[out8][katalog][G]")
{
    // Source: D p. 294
    GIVEN("set A and all outputs are on after the central ON")
    {
        Out8Device dev(Out8Config::setA());
        dev.receiveOn(centralAddress(), 1);
        REQUIRE(dev.onMask() == 0xFF);

        WHEN("2 s later OFF is received on the central address 1/0/30")
        {
            dev.advanceTime(2000);
            dev.receiveOn(centralAddress(), 0);

            THEN("all eight outputs are off")
            {
                REQUIRE(dev.onMask() == 0x00);
            }
        }
    }
}

SCENARIO("R-01 feedback 1 reports 1 on ON and 0 on OFF", "[out8][katalog][R]")
{
    // Source: D p. 298, 299
    GIVEN("set A and output 1 is off")
    {
        Out8Device dev(Out8Config::setA());

        WHEN("switching object 1 receives ON")
        {
            dev.receiveSwitching(1, 1);

            THEN("feedback 1 sends 1")
            {
                REQUIRE(dev.sentFeedback(1) == std::vector<unsigned>{1});
            }

            AND_WHEN("switching object 1 then receives OFF")
            {
                dev.clearSent();
                dev.receiveSwitching(1, 0);

                THEN("feedback 1 sends 0")
                {
                    REQUIRE(dev.sentFeedback(1) == std::vector<unsigned>{0});
                }
            }
        }
    }
}

SCENARIO("R-02 inverted feedback 3 reports 0 on ON and 1 on OFF", "[out8][katalog][R]")
{
    // Source: D p. 299
    GIVEN("set A with inverted feedback of output 3")
    {
        Out8Device dev(Out8Config::setA());

        WHEN("switching object 3 receives ON")
        {
            dev.receiveSwitching(3, 1);

            THEN("feedback 3 sends 0")
            {
                REQUIRE(dev.sentFeedback(3) == std::vector<unsigned>{0});
            }

            AND_WHEN("switching object 3 then receives OFF")
            {
                dev.clearSent();
                dev.receiveSwitching(3, 0);

                THEN("feedback 3 sends 1")
                {
                    REQUIRE(dev.sentFeedback(3) == std::vector<unsigned>{1});
                }
            }
        }
    }
}

SCENARIO("R-03 output 4 without feedback sends no feedback telegram", "[out8][katalog][R]")
{
    // Source: D p. 299
    GIVEN("set A with feedback of output 4 set to none")
    {
        Out8Device dev(Out8Config::setA());

        WHEN("switching object 4 receives ON")
        {
            dev.receiveSwitching(4, 1);

            THEN("output 4 is on and no telegram is sent")
            {
                REQUIRE(dev.contactClosed(4));
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

SCENARIO("G-07 read request on switching object 1 gets no response", "[out8][katalog][G]")
{
    // Source: D p. 297 (flags of the switching object: communication and write, no read)
    GIVEN("set A and output 1 is on")
    {
        Out8Device dev(Out8Config::setA());
        dev.receiveSwitching(1, 1);
        REQUIRE(dev.contactClosed(1));
        dev.clearSent();

        WHEN("a read request arrives on the group address of switching object 1")
        {
            dev.receiveRead(catalogueSwitchingAddress(1));

            THEN("no response is sent and output 1 stays on")
            {
                REQUIRE(dev.sentResponses(catalogueSwitchingAddress(1)) == 0);
                REQUIRE(dev.contactClosed(1));
            }
        }
    }
}

SCENARIO("G-08 switching ON again keeps output 1 on without feedback", "[out8][katalog][G]")
{
    // Source: interpretation confirmed on 2026-11-13 (no page in D)
    GIVEN("set A and output 1 is on")
    {
        Out8Device dev(Out8Config::setA());
        dev.receiveSwitching(1, 1);
        REQUIRE(dev.contactClosed(1));
        dev.clearSent();

        WHEN("switching object 1 receives ON")
        {
            dev.receiveSwitching(1, 1);

            THEN("output 1 stays on and feedback 1 sends nothing")
            {
                REQUIRE(dev.contactClosed(1));
                REQUIRE(dev.sentFeedback(1).empty());
            }
        }
    }
}
