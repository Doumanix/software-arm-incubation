/*
 *  catalog_switch.cpp - Scenario catalogue in8, groups EP (debouncing), S (switching) and Z (cyclic sending), set A
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in8_device.h"
#include "catch.hpp"

// Source D: Jung technical documentation en_2114reg_2118reg_2126reg_td.pdf, pages as given per scenario.
// Source V: ETS product database ets2.vd_ of the Jung 2118, parameter IDs as given per scenario.
// Set A: input 1 x.1 rising ON / falling OFF, x.2 the other way round; input 2 x.1 rising TOGGLE; input 3 as input 1,
// cyclic on ON and OFF, x.1 every 1.04 s * 3, x.2 every 2.08 s * 3; input 4 x.1 ON/OFF, cyclic on ON every
// 1.04 s * 3; input 8 has no function. Time 0 is the moment the edge is valid after the debounce time.

namespace
{
    constexpr unsigned DebounceMs = CatalogDebounceMs;
    constexpr unsigned CycleInput3x1 = catalogTime(3, 3); //!< 3 * 1.04 s, set A input 3 and 4
    constexpr unsigned CycleInput3x2 = catalogTime(4, 3); //!< 3 * 2.08 s, set A input 3
} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// 4.1 EP debouncing
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("EP-01 a pulse shorter than the debounce time sends nothing", "[in8][katalog][ep]")
{
    // Source: D p. 110, V 161506 (10 * 0.5 ms = 5 ms); catalogue 4.1 EP-01
    GIVEN("set A and input 1 is 0")
    {
        In8Device dev(In8Config::setA());

        WHEN("input 1 is 1 for 4 ms and then 0")
        {
            dev.setInputPin(1, true);
            dev.runFor(DebounceMs - 1);
            dev.setInputPin(1, false);
            dev.runFor(100);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

SCENARIO("EP-02 an input that stays sends after the debounce time", "[in8][katalog][ep]")
{
    // Source: D p. 110, V 161506; catalogue 4.1 EP-02
    GIVEN("set A and input 1 is 0")
    {
        In8Device dev(In8Config::setA());

        WHEN("input 1 changes to 1 and stays")
        {
            dev.setInputPin(1, true);
            dev.resetClock();
            dev.runFor(DebounceMs - 1);
            REQUIRE(dev.sentCount() == 0);
            dev.runFor(1);

            THEN("5 ms after the edge object 0 is 1 and object 8 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentTimesOn(primaryObject(1)) == std::vector<unsigned>{DebounceMs});
                REQUIRE(dev.sentOn(secondaryObject(1)) == std::vector<unsigned>{0});
                REQUIRE(dev.sentTimesOn(secondaryObject(1)) == std::vector<unsigned>{DebounceMs});
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.2 S switching
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("S-01 rising edge at input 1 sends ON on x.1 and OFF on x.2", "[in8][katalog][s]")
{
    // Source: D p. 110 (two objects, command per edge), V 161680/161676; catalogue 4.2 S-01
    GIVEN("set A and input 1 is 0")
    {
        In8Device dev(In8Config::setA());

        WHEN("input 1 rises")
        {
            dev.setInput(1, true);

            THEN("object 0 is 1 and object 8 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(secondaryObject(1)) == std::vector<unsigned>{0});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("S-02 falling edge at input 1 sends OFF on x.1 and ON on x.2", "[in8][katalog][s]")
{
    // Source: D p. 110, V 162271/162259; catalogue 4.2 S-02
    GIVEN("set A after S-01")
    {
        In8Device dev(In8Config::setA());
        dev.setInput(1, true);
        dev.clearSent();

        WHEN("input 1 falls")
        {
            dev.setInput(1, false);

            THEN("object 0 is 0 and object 8 is 1")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == std::vector<unsigned>{0});
                REQUIRE(dev.sentOn(secondaryObject(1)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("S-03 input 2 toggles on the rising edge and ignores the falling edge", "[in8][katalog][s]")
{
    // Source: D p. 110 (TOGGLE, no reaction); catalogue 4.2 S-03
    GIVEN("set A and object 1 is 0")
    {
        In8Device dev(In8Config::setA());

        WHEN("input 2 rises, falls and rises")
        {
            dev.setInput(2, true);
            REQUIRE(dev.sentOn(primaryObject(2)) == std::vector<unsigned>{1});
            dev.runFor(100);
            dev.setInput(2, false);
            REQUIRE(dev.sentOn(primaryObject(2)) == std::vector<unsigned>{1});
            dev.runFor(100);
            dev.setInput(2, true);

            THEN("object 1 is 1, nothing on the falling edge, then object 1 is 0; object 9 never")
            {
                REQUIRE(dev.sentOn(primaryObject(2)) == (std::vector<unsigned>{1, 0}));
                REQUIRE(dev.sentOn(secondaryObject(2)).empty());
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("S-04 toggle refers to the object value written from the bus", "[in8][katalog][s]")
{
    // Source: D p. 112 (flag S), V wording; catalogue 4.2 S-04
    GIVEN("set A and object 1 is 0")
    {
        In8Device dev(In8Config::setA());

        WHEN("object 1 receives 1 from the bus and input 2 rises")
        {
            dev.receiveObject(primaryObject(2), 1);
            dev.setInput(2, true);

            THEN("object 1 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(2)) == std::vector<unsigned>{0});
            }
        }
    }
}

SCENARIO("S-05 input 8 without function sends nothing", "[in8][katalog][s]")
{
    // Source: V wording ("keine Funktion"); catalogue 4.2 S-05
    GIVEN("set A")
    {
        In8Device dev(In8Config::setA());

        WHEN("input 8 rises and falls")
        {
            dev.setInput(8, true);
            dev.runFor(100);
            dev.setInput(8, false);
            dev.runFor(100);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.3 Z cyclic sending
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("Z-01 input 3 repeats x.1 every 3.12 s and x.2 every 6.24 s", "[in8][katalog][z]")
{
    // Source: D p. 110, V 161922/162593/162573; catalogue 4.3 Z-01. The cycle runs freely from the end of the
    // power-up (F3); the edge comes right after it.
    GIVEN("set A and input 3 rises at time 0")
    {
        In8Device dev(In8Config::setA());
        dev.setInput(3, true);
        dev.resetClock();

        WHEN("10 s pass")
        {
            dev.runUntil(10000);

            THEN("object 2 is 1 at 0, 3.12, 6.24, 9.36 s and object 10 is 0 at 0 and 6.24 s")
            {
                REQUIRE(dev.sentOn(primaryObject(3)) == (std::vector<unsigned>{1, 1, 1, 1}));
                const std::vector<unsigned> times = dev.sentTimesOn(primaryObject(3));
                REQUIRE(times[0] == 0);
                for (unsigned k = 1; k < 4; k++)
                {
                    CAPTURE(k, times[k]);
                    REQUIRE(withinCatalogTolerance(times[k], k * CycleInput3x1));
                }
                REQUIRE(dev.sentOn(secondaryObject(3)) == (std::vector<unsigned>{0, 0}));
                const std::vector<unsigned> timesX2 = dev.sentTimesOn(secondaryObject(3));
                REQUIRE(timesX2[0] == 0);
                CAPTURE(timesX2[1]);
                REQUIRE(withinCatalogTolerance(timesX2[1], CycleInput3x2));
            }
        }
    }
}

SCENARIO("Z-02 input 4 repeats only ON", "[in8][katalog][z]")
{
    // Source: D p. 110, V wording ("bei EIN"); catalogue 4.3 Z-02
    GIVEN("set A, input 4 rises at time 0")
    {
        In8Device dev(In8Config::setA());
        dev.setInput(4, true);
        dev.resetClock();

        WHEN("input 4 falls at 4 s and the time runs until 10 s")
        {
            dev.edgeAt(4, false, 4000);
            dev.runUntil(10000);

            THEN("object 3 is 1 at 0 and 3.12 s, 0 at 4 s, then no repetition; object 11 never")
            {
                REQUIRE(dev.sentOn(primaryObject(4)) == (std::vector<unsigned>{1, 1, 0}));
                const std::vector<unsigned> times = dev.sentTimesOn(primaryObject(4));
                REQUIRE(times[0] == 0);
                CAPTURE(times[1]);
                REQUIRE(withinCatalogTolerance(times[1], CycleInput3x1));
                REQUIRE(times[2] == 4000);
                REQUIRE(dev.sentOn(secondaryObject(4)).empty());
            }
        }
    }
}

SCENARIO("Z-03 edges send at once and the cycle stays on its raster from the power-up", "[in8][katalog][z]")
{
    // Source: decision F3: the cycle runs freely from the power-up; catalogue 4.3 Z-03
    GIVEN("set A, input 3 rises at time 0")
    {
        In8Device dev(In8Config::setA());
        dev.setInput(3, true);
        dev.resetClock();

        WHEN("input 3 falls at 4.12 s and rises at 4.5 s, the time runs until 10 s")
        {
            dev.runUntil(4000);
            dev.clearSent();
            dev.edgeAt(3, false, 4120);
            dev.edgeAt(3, true, 4500);
            dev.runUntil(10000);

            THEN("object 2 is 0 at 4.12 s and 1 at 4.5 s, the repetitions follow at 6.24 and 9.36 s")
            {
                REQUIRE(dev.sentOn(primaryObject(3)) == (std::vector<unsigned>{0, 1, 1, 1}));
                const std::vector<unsigned> times = dev.sentTimesOn(primaryObject(3));
                REQUIRE(times[0] == 4120);
                REQUIRE(times[1] == 4500);
                CAPTURE(times[2], times[3]);
                REQUIRE(withinCatalogTolerance(times[2], 2 * CycleInput3x1));
                REQUIRE(withinCatalogTolerance(times[3], 3 * CycleInput3x1));
            }
        }
    }
}

SCENARIO("Z-04 the repetition follows the object value written from the bus", "[in8][katalog][z]")
{
    // Source: D p. 110 ("object value"); catalogue 4.3 Z-04
    GIVEN("set A, input 4 is 1 and the cycle runs")
    {
        In8Device dev(In8Config::setA());
        dev.setInput(4, true);
        dev.runFor(CycleInput3x1 + 100);
        REQUIRE(dev.sentOn(primaryObject(4)) == (std::vector<unsigned>{1, 1}));
        dev.clearSent();

        WHEN("object 3 receives 0 from the bus")
        {
            dev.receiveObject(primaryObject(4), 0);
            dev.runFor(10000);

            THEN("no further repetitions are sent")
            {
                REQUIRE(dev.sentOn(primaryObject(4)).empty());
            }
        }
    }
}
