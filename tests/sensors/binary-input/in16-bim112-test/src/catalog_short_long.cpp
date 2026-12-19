/*
 *  catalog_short_long.cpp - Scenario catalogue in16, groups KL (switch short/long) and SZ (scene), set B
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16_device.h"
#include "catch.hpp"

// Source H: MDT technical manual binary inputs BE, 7/2013 (MDT_THB_Binaereingang_01.pdf), pages as given per scenario.
// Set B: A to E short/long with (short, long) A (ON, OFF), B (toggle, toggle), C (value 50, scene 5),
// D (nothing, ON), E (OFF, nothing); F scene 3 without, G scene 10 and H scene 64 with the save function; time of the
// long press T_L = 1 s. Assumption: the long action when T_L is reached, the short action on release. Time 0 is the
// moment the rising edge is valid after the debounce time.

// ---------------------------------------------------------------------------------------------------------------------
// KL switch short/long
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("KL-01 a short press of A sends ON on release", "[in16][katalog][kl]")
{
    // Source: H p. 36-37; assumption: the long action when T_L is reached, the short action on release
    GIVEN("set B")
    {
        In16Device dev('B');

        WHEN("A is pressed short")
        {
            dev.setInput('A', true);
            dev.resetClock();
            dev.edgeAt('A', false, CATALOG_SHORT_HOLD_MS);

            THEN("on release object 0 is 1, object 2 nothing")
            {
                REQUIRE(dev.sentOn(0) == std::vector<uint32_t>{1});
                REQUIRE(dev.sentTimesOn(0).size() == 1);
                REQUIRE(withinCatalogTolerance(dev.sentTimesOn(0)[0], CATALOG_SHORT_HOLD_MS));
                REQUIRE(dev.sentOn(2) == std::vector<uint32_t>{});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("KL-02 a long press of A sends OFF on the long object when T_L is reached", "[in16][katalog][kl]")
{
    // Source: H p. 37; assumption: the long action when T_L is reached, the short action on release
    GIVEN("set B")
    {
        In16Device dev('B');

        WHEN("A is pressed long")
        {
            dev.setInput('A', true);
            dev.resetClock();
            dev.edgeAt('A', false, CATALOG_LONG_HOLD_MS);
            dev.runFor(100);

            THEN("object 2 is 0 at 1 s, nothing on release, object 0 never")
            {
                REQUIRE(dev.sentOn(2) == std::vector<uint32_t>{0});
                const uint32_t time = dev.sentTimesOn(2)[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, CATALOG_LONG_PRESS_MS));
                REQUIRE(dev.sentOn(0) == std::vector<uint32_t>{});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("KL-03 a short press of B toggles with the value for toggling", "[in16][katalog][kl]")
{
    // Source: H p. 37, p. 25
    GIVEN("set B and object 6 = 1 from the bus")
    {
        In16Device dev('B');
        dev.receiveObject(6, 1);

        WHEN("B is pressed short")
        {
            dev.press('B', CATALOG_SHORT_HOLD_MS);

            THEN("object 5 is 0")
            {
                REQUIRE(dev.sentOn(5) == std::vector<uint32_t>{0});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("KL-04 a long press of B toggles with the value for toggling long", "[in16][katalog][kl]")
{
    // Source: H p. 37
    GIVEN("set B and object 8 = 0 from the bus")
    {
        In16Device dev('B');
        dev.receiveObject(8, 0);

        WHEN("B is pressed long")
        {
            dev.setInput('B', true);
            dev.resetClock();
            dev.edgeAt('B', false, CATALOG_LONG_HOLD_MS);

            THEN("object 7 is 1 at 1 s")
            {
                REQUIRE(dev.sentOn(7) == std::vector<uint32_t>{1});
                const uint32_t time = dev.sentTimesOn(7)[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, CATALOG_LONG_PRESS_MS));
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("KL-05 C sends a byte value short and a scene long", "[in16][katalog][kl]")
{
    // Source: H p. 38, table 33
    GIVEN("set B")
    {
        In16Device dev('B');

        WHEN("C is pressed short, then long")
        {
            dev.press('C', CATALOG_SHORT_HOLD_MS);
            dev.runFor(300);
            dev.press('C', CATALOG_LONG_HOLD_MS);

            THEN("object 10 is 50 (1 byte), object 12 is 4 (scene 5)")
            {
                REQUIRE(dev.sentOn(10) == std::vector<uint32_t>{50});
                REQUIRE(dev.sentOn(12) == std::vector<uint32_t>{4});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("KL-06 D does nothing short and sends ON long", "[in16][katalog][kl]")
{
    // Source: H p. 36 ("Nichts")
    GIVEN("set B")
    {
        In16Device dev('B');

        WHEN("D is pressed short")
        {
            dev.press('D', CATALOG_SHORT_HOLD_MS);
            dev.runFor(300);

            THEN("nothing is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }

            AND_WHEN("D is pressed long")
            {
                dev.setInput('D', true);
                dev.resetClock();
                dev.edgeAt('D', false, CATALOG_LONG_HOLD_MS);

                THEN("object 17 is 1 at 1 s")
                {
                    REQUIRE(dev.sentOn(17) == std::vector<uint32_t>{1});
                    const uint32_t time = dev.sentTimesOn(17)[0];
                    CAPTURE(time);
                    REQUIRE(withinCatalogTolerance(time, CATALOG_LONG_PRESS_MS));
                    REQUIRE(dev.sentCount() == 1);
                }
            }
        }
    }
}

SCENARIO("KL-07 a long press of E with the long action nothing sends nothing", "[in16][katalog][kl]")
{
    // Source: H p. 36; assumption: short/long: nothing
    GIVEN("set B")
    {
        In16Device dev('B');

        WHEN("E is pressed long")
        {
            dev.press('E', CATALOG_LONG_HOLD_MS);
            dev.runFor(300);

            THEN("nothing is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// SZ scene
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("SZ-01 a short press of F recalls scene 3 on release", "[in16][katalog][sz]")
{
    // Source: H p. 32-33, table 28
    GIVEN("set B")
    {
        In16Device dev('B');

        WHEN("F is pressed short")
        {
            dev.setInput('F', true);
            dev.resetClock();
            dev.edgeAt('F', false, CATALOG_SHORT_HOLD_MS);

            THEN("on release object 27 is 2")
            {
                REQUIRE(dev.sentOn(27) == std::vector<uint32_t>{2});
                REQUIRE(dev.sentTimesOn(27).size() == 1);
                REQUIRE(withinCatalogTolerance(dev.sentTimesOn(27)[0], CATALOG_SHORT_HOLD_MS));
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("SZ-02 a long press of F without the save function recalls the scene on release",
         "[in16][katalog][sz]")
{
    // Source: H p. 32; assumption: scene: recall on release
    GIVEN("set B")
    {
        In16Device dev('B');

        WHEN("F is pressed long")
        {
            dev.setInput('F', true);
            dev.resetClock();
            dev.edgeAt('F', false, CATALOG_LONG_HOLD_MS);

            THEN("on release object 27 is 2")
            {
                REQUIRE(dev.sentOn(27) == std::vector<uint32_t>{2});
                REQUIRE(dev.sentTimesOn(27).size() == 1);
                REQUIRE(withinCatalogTolerance(dev.sentTimesOn(27)[0], CATALOG_LONG_HOLD_MS));
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("SZ-03 a short press of G recalls scene 10", "[in16][katalog][sz]")
{
    // Source: H p. 33
    GIVEN("set B")
    {
        In16Device dev('B');

        WHEN("G is pressed short")
        {
            dev.press('G', CATALOG_SHORT_HOLD_MS);

            THEN("object 32 is 9")
            {
                REQUIRE(dev.sentOn(32) == std::vector<uint32_t>{9});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("SZ-04 a long press of G saves scene 10 when T_L is reached", "[in16][katalog][sz]")
{
    // Source: H p. 32-33; assumption: the long action when T_L is reached, the short action on release
    GIVEN("set B")
    {
        In16Device dev('B');

        WHEN("G is pressed long")
        {
            dev.setInput('G', true);
            dev.resetClock();
            dev.edgeAt('G', false, CATALOG_LONG_HOLD_MS);
            dev.runFor(100);

            THEN("object 32 is 0x89 at 1 s, no recall on release")
            {
                REQUIRE(dev.sentOn(32) == std::vector<uint32_t>{0x89});
                const uint32_t time = dev.sentTimesOn(32)[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, CATALOG_LONG_PRESS_MS));
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("SZ-05 H recalls and saves scene 64", "[in16][katalog][sz]")
{
    // Source: H p. 32 (1-64), p. 33 (coding)
    GIVEN("set B")
    {
        In16Device dev('B');

        WHEN("H is pressed short, then long")
        {
            dev.press('H', CATALOG_SHORT_HOLD_MS);
            dev.runFor(300);
            dev.press('H', CATALOG_LONG_HOLD_MS);

            THEN("object 37 is 0x3F, then 0xBF")
            {
                REQUIRE(dev.sentOn(37) == std::vector<uint32_t>{0x3F, 0xBF});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}
