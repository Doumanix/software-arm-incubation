/*
 *  catalog_blind.cpp - Scenario catalogue in16, group J (blind), set D
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16_device.h"
#include "catch.hpp"

// Source H: MDT technical manual binary inputs BE, 7/2013 (MDT_THB_Binaereingang_01.pdf), pages as given per scenario.
// Source P: ETS product database MDT_KP_BE_01_Binary_Input_V20a.knxprod, application M-0083_A-0030-20.
// Set D (catalogue 3.2): A/B grouped "Up, Down", long = move (objects 0 move, 1 slat/stop); C/D grouped "Down, Up",
// short = move (objects 10, 11); E one-button (objects 20, 21, value for change of direction 22); F one-button, short =
// move (objects 25, 26, 27). T_L = 1 s; decision F11: bits from P, meaning DPT 1.008 (0 = up). Time 0 is the moment
// the rising edge is valid after the debounce time.

SCENARIO("J-01 a long press of A moves up", "[in16][katalog][j]")
{
    // Source: H p. 20, tables 11/12, P d_ConfigShutter, decision F11; catalogue 4.10 J-01
    GIVEN("set D")
    {
        In16Device dev('D');

        WHEN("A is pressed long")
        {
            dev.setInput('A', true);
            dev.resetClock();
            dev.edgeAt('A', false, CatalogLongHoldMs);
            dev.runFor(100);

            THEN("object 0 is 0 at 1 s, nothing on release")
            {
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{0});
                const unsigned time = dev.sentTimesOn(0)[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, CatalogLongPressMs));
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("J-02 a long press of B moves down", "[in16][katalog][j]")
{
    // Source: H p. 20, tables 11/12, P d_ConfigShutter, decision F11; catalogue 4.10 J-02
    GIVEN("set D")
    {
        In16Device dev('D');

        WHEN("B is pressed long")
        {
            dev.setInput('B', true);
            dev.resetClock();
            dev.edgeAt('B', false, CatalogLongHoldMs);

            THEN("object 0 is 1 at 1 s")
            {
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{1});
                const unsigned time = dev.sentTimesOn(0)[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, CatalogLongPressMs));
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("J-03 short presses of A and B send slat/stop", "[in16][katalog][j]")
{
    // Source: H p. 20, decision F11; catalogue 4.10 J-03
    GIVEN("set D")
    {
        In16Device dev('D');

        WHEN("A is pressed short, then B")
        {
            dev.press('A', CatalogShortHoldMs);
            dev.runFor(300);
            dev.press('B', CatalogShortHoldMs);

            THEN("object 1 is 0, then 1, each on release")
            {
                REQUIRE(dev.sentOn(1) == std::vector<unsigned>{0, 1});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("J-04 short presses of C and D move", "[in16][katalog][j]")
{
    // Source: H p. 20 (exchange), P "Operating function"; catalogue 4.10 J-04
    GIVEN("set D")
    {
        In16Device dev('D');

        WHEN("C is pressed short, then D")
        {
            dev.press('C', CatalogShortHoldMs);
            dev.runFor(300);
            dev.press('D', CatalogShortHoldMs);

            THEN("object 10 is 1, then 0")
            {
                REQUIRE(dev.sentOn(10) == std::vector<unsigned>{1, 0});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("J-05 a long press of C sends slat/stop", "[in16][katalog][j]")
{
    // Source: H p. 20 (exchange), P "Operating function"; catalogue 4.10 J-05
    GIVEN("set D")
    {
        In16Device dev('D');

        WHEN("C is pressed long")
        {
            dev.setInput('C', true);
            dev.resetClock();
            dev.edgeAt('C', false, CatalogLongHoldMs);

            THEN("object 11 is 1 at 1 s")
            {
                REQUIRE(dev.sentOn(11) == std::vector<unsigned>{1});
                const unsigned time = dev.sentTimesOn(11)[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, CatalogLongPressMs));
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("J-06 one-button blind moves against the value for change of direction", "[in16][katalog][j]")
{
    // Source: H p. 40 (complementary); catalogue 4.10 J-06
    GIVEN("set D and object 22 = 1 from the bus")
    {
        In16Device dev('D');
        dev.receiveObject(22, 1);

        WHEN("E is pressed long")
        {
            dev.setInput('E', true);
            dev.resetClock();
            dev.edgeAt('E', false, CatalogLongHoldMs);

            THEN("object 20 is 0 at 1 s")
            {
                REQUIRE(dev.sentOn(20) == std::vector<unsigned>{0});
                const unsigned time = dev.sentTimesOn(20)[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, CatalogLongPressMs));
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("J-07 a short press of the one-button blind sends the complement on slat/stop",
         "[in16][katalog][j]")
{
    // Source: H p. 40, decision F12 (complement of the value for change of direction, as when moving); catalogue
    // 4.10 J-07
    GIVEN("set D and object 22 = 0 from the bus")
    {
        In16Device dev('D');
        dev.receiveObject(22, 0);

        WHEN("E is pressed long, then short")
        {
            dev.setInput('E', true);
            dev.resetClock();
            dev.edgeAt('E', false, CatalogLongHoldMs);
            dev.runFor(300);
            dev.press('E', CatalogShortHoldMs);

            THEN("object 20 is 1 at 1 s; on the short press object 21 is 1")
            {
                REQUIRE(dev.sentOn(20) == std::vector<unsigned>{1});
                const unsigned time = dev.sentTimesOn(20)[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, CatalogLongPressMs));
                REQUIRE(dev.sentOn(21) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("J-08 a short press of the one-button blind F moves", "[in16][katalog][j]")
{
    // Source: H p. 40; catalogue 4.10 J-08
    GIVEN("set D and object 27 = 1 from the bus")
    {
        In16Device dev('D');
        dev.receiveObject(27, 1);

        WHEN("F is pressed short")
        {
            dev.press('F', CatalogShortHoldMs);

            THEN("object 25 is 0")
            {
                REQUIRE(dev.sentOn(25) == std::vector<unsigned>{0});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("J-09 a long press of the one-button blind F sends the complement on slat/stop",
         "[in16][katalog][j]")
{
    // Source: H p. 40, decision F12 by analogy (complement of the value for change of direction); catalogue 4.10 J-09
    GIVEN("set D and object 27 = 1 from the bus")
    {
        In16Device dev('D');
        dev.receiveObject(27, 1);

        WHEN("F is pressed long")
        {
            dev.setInput('F', true);
            dev.resetClock();
            dev.edgeAt('F', false, CatalogLongHoldMs);

            THEN("object 26 is 0 at 1 s")
            {
                REQUIRE(dev.sentOn(26) == std::vector<unsigned>{0});
                const unsigned time = dev.sentTimesOn(26)[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, CatalogLongPressMs));
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}
