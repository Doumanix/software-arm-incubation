/*
 *  catalog_dim.cpp - Scenario catalogue in16, group DI (dimming), set C
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16_device.h"
#include "catch.hpp"

// Source H: MDT technical manual binary inputs BE, 7/2013 (MDT_THB_Binaereingang_01.pdf), pages as given per scenario.
// Source P: ETS product database MDT_KP_BE_01_Binary_Input_V20a.knxprod, application M-0083_A-0030-20.
// Set C (catalogue 3.2): A/B grouped brighter/darker on objects 0 and 1, C/D grouped darker/brighter on objects 10 and
// 11, E one-button 100 % without repetition (objects 20, 21, value for toggling 22), F one-button 25 % with repetition
// every 500 ms (objects 25, 26, 27). T_L = 1 s; decision F5: dimming when T_L is reached, switching on release. A dim
// stop is 0x00 or 0x08 (H p. 50). Time 0 is the moment the rising edge is valid after the debounce time.

namespace
{
    // DPT 3.007: bit 3 direction, bits 2..0 step code; step code 0 = stop (H p. 50)
    constexpr unsigned DimStepMask = 0x07;
    constexpr unsigned DimBrighter100 = 0x09;
    constexpr unsigned DimDarker100 = 0x01;
    constexpr unsigned DimBrighter25 = 0x0B;

    bool isDimStop(unsigned value)
    {
        return (value & DimStepMask) == 0;
    }
} // namespace

SCENARIO("DI-01 short presses of the pair A/B switch ON and OFF", "[in16][katalog][di]")
{
    // Source: H p. 18-19, table 10; catalogue 4.9 DI-01. Object 5 has no group address in set C; no other telegram is
    // sent.
    GIVEN("set C")
    {
        In16Device dev('C');

        WHEN("A is pressed short, then B")
        {
            dev.press('A', CatalogShortHoldMs);
            dev.runFor(300);
            dev.press('B', CatalogShortHoldMs);

            THEN("object 0 is 1, then 0, object 5 never")
            {
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{1, 0});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("DI-02 a long press of A dims brighter until release", "[in16][katalog][di]")
{
    // Source: H p. 18 (100 %, start-stop); catalogue 4.9 DI-02
    GIVEN("set C")
    {
        In16Device dev('C');

        WHEN("A is pressed 3 s")
        {
            dev.setInput('A', true);
            dev.resetClock();
            dev.edgeAt('A', false, 3000);

            THEN("object 1 is 0x09 at 1 s, nothing until release, then stop")
            {
                const std::vector<unsigned> values = dev.sentOn(1);
                REQUIRE(values.size() == 2);
                REQUIRE(values[0] == DimBrighter100);
                REQUIRE(isDimStop(values[1]));
                const std::vector<unsigned> times = dev.sentTimesOn(1);
                CAPTURE(times);
                REQUIRE(withinCatalogTolerance(times[0], CatalogLongPressMs));
                REQUIRE(withinCatalogTolerance(times[1], 3000));
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("DI-03 a long press of B dims darker until release", "[in16][katalog][di]")
{
    // Source: H p. 18-19; catalogue 4.9 DI-03
    GIVEN("set C")
    {
        In16Device dev('C');

        WHEN("B is pressed 3 s")
        {
            dev.setInput('B', true);
            dev.resetClock();
            dev.edgeAt('B', false, 3000);

            THEN("object 1 is 0x01 at 1 s, stop on release")
            {
                const std::vector<unsigned> values = dev.sentOn(1);
                REQUIRE(values.size() == 2);
                REQUIRE(values[0] == DimDarker100);
                REQUIRE(isDimStop(values[1]));
                const std::vector<unsigned> times = dev.sentTimesOn(1);
                CAPTURE(times);
                REQUIRE(withinCatalogTolerance(times[0], CatalogLongPressMs));
                REQUIRE(withinCatalogTolerance(times[1], 3000));
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("DI-04 the pair C/D works the other way round", "[in16][katalog][di]")
{
    // Source: H p. 19, table 10; catalogue 4.9 DI-04
    GIVEN("set C")
    {
        In16Device dev('C');

        WHEN("C short, D short, C 3 s, D 3 s")
        {
            dev.press('C', CatalogShortHoldMs);
            dev.runFor(300);
            dev.press('D', CatalogShortHoldMs);
            dev.runFor(300);
            dev.press('C', 3000);
            dev.runFor(300);
            dev.press('D', 3000);

            THEN("object 10 is 0, then 1; object 11 is 0x01 and stop, then 0x09 and stop")
            {
                REQUIRE(dev.sentOn(10) == std::vector<unsigned>{0, 1});
                const std::vector<unsigned> values = dev.sentOn(11);
                REQUIRE(values.size() == 4);
                REQUIRE(values[0] == DimDarker100);
                REQUIRE(isDimStop(values[1]));
                REQUIRE(values[2] == DimBrighter100);
                REQUIRE(isDimStop(values[3]));
                REQUIRE(dev.sentCount() == 6);
            }
        }
    }
}

SCENARIO("DI-05 one-button dimming switches with the value for toggling from the bus", "[in16][katalog][di]")
{
    // Source: H p. 39; catalogue 4.9 DI-05
    GIVEN("set C and object 22 = 0 from the bus")
    {
        In16Device dev('C');
        dev.receiveObject(22, 0);

        WHEN("E is pressed short, object 22 = 1 arrives, E is pressed short")
        {
            dev.press('E', CatalogShortHoldMs);
            dev.runFor(300);
            dev.receiveObject(22, 1);
            dev.press('E', CatalogShortHoldMs);

            THEN("object 20 is 1, then 0")
            {
                REQUIRE(dev.sentOn(20) == std::vector<unsigned>{1, 0});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("DI-06 one-button dimming changes its direction with every long press", "[in16][katalog][di]")
{
    // Source: H p. 39, decision F9 (the first direction after the start is brighter); catalogue 4.9 DI-06
    GIVEN("set C")
    {
        In16Device dev('C');

        WHEN("E is pressed 3 s twice")
        {
            dev.setInput('E', true);
            dev.resetClock();
            dev.edgeAt('E', false, 3000);
            dev.edgeAt('E', true, 4000);
            dev.edgeAt('E', false, 7000);

            THEN("brighter, then darker, each 100 % at 1 s and stop on release, no repetition")
            {
                const std::vector<unsigned> values = dev.sentOn(21);
                REQUIRE(values.size() == 4);
                REQUIRE(values[0] == DimBrighter100);
                REQUIRE(isDimStop(values[1]));
                REQUIRE(values[2] == DimDarker100);
                REQUIRE(isDimStop(values[3]));
                const std::vector<unsigned> times = dev.sentTimesOn(21);
                CAPTURE(times);
                REQUIRE(withinCatalogTolerance(times[0], CatalogLongPressMs));
                REQUIRE(withinCatalogTolerance(times[1], 3000));
                REQUIRE(withinCatalogTolerance(times[2], 4000 + CatalogLongPressMs));
                REQUIRE(withinCatalogTolerance(times[3], 7000));
                REQUIRE(dev.sentCount() == 4);
            }
        }
    }
}

SCENARIO("DI-07 one-button dimming with steps repeats the step until release", "[in16][katalog][di]")
{
    // Source: P dim steps and repetition, H p. 9, decisions F9 and F10; catalogue 4.9 DI-07
    GIVEN("set C")
    {
        In16Device dev('C');

        WHEN("F is pressed 2.2 s")
        {
            dev.setInput('F', true);
            dev.resetClock();
            dev.edgeAt('F', false, 2200);

            THEN("object 26 is 0x0B at 1 s, 1.5 s and 2.0 s, stop at 2.2 s")
            {
                const std::vector<unsigned> values = dev.sentOn(26);
                REQUIRE(values.size() == 4);
                REQUIRE(values[0] == DimBrighter25);
                REQUIRE(values[1] == DimBrighter25);
                REQUIRE(values[2] == DimBrighter25);
                REQUIRE(isDimStop(values[3]));
                const std::vector<unsigned> times = dev.sentTimesOn(26);
                CAPTURE(times);
                REQUIRE(withinCatalogTolerance(times[0], CatalogLongPressMs));
                REQUIRE(withinCatalogTolerance(times[1], CatalogLongPressMs + CatalogDimRepeatMs));
                REQUIRE(withinCatalogTolerance(times[2], CatalogLongPressMs + 2 * CatalogDimRepeatMs));
                REQUIRE(withinCatalogTolerance(times[3], 2200));
                REQUIRE(dev.sentCount() == 4);
            }
        }
    }
}

SCENARIO("DI-08 own switching does not change the value for toggling of one-button dimming",
         "[in16][katalog][di]")
{
    // Source: H p. 39, decision F8 (only over the bus); catalogue 4.9 DI-08
    GIVEN("set C, never a telegram on object 22")
    {
        In16Device dev('C');

        WHEN("E is pressed short twice")
        {
            dev.press('E', CatalogShortHoldMs);
            dev.runFor(300);
            dev.press('E', CatalogShortHoldMs);

            THEN("twice object 20 is 1")
            {
                REQUIRE(dev.sentOn(20) == std::vector<unsigned>{1, 1});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}
