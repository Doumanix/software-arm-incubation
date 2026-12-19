/*
 *  catalog_dim.cpp - Scenario catalogue in8, groups DI (dimming) and DS (lock of dimming inputs), set B
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in8_device.h"
#include "catch.hpp"

// Source D: Jung technical documentation en_2114reg_2118reg_2126reg_td.pdf, pages as given per scenario.
// Source V: ETS product database ets2.vd_ of the Jung 2118, parameter IDs as given per scenario.
// Set B: input 1 one-hand, brighter 50 %, darker 25 %, stop; input 2 brighter (ON) 50 %, stop, repetition;
// input 3 darker (OFF) 25 %, no stop; input 4 brighter (TOGGLE) 12.5 %, stop, locked = 1, begin TOGGLE, end OFF;
// input 5 darker (TOGGLE) 50 %, stop, locked = 0, begin ON; input 6 one-hand, stop, repetition, locked = 1.
// Time 0 is the rising edge. The dimming object 8 + c is a 4 bit object: bit 3 brighter, bits 2..0 step, 0 = stop.

namespace
{
    constexpr uint32_t SWITCH_OR_DIM_MS = catalogTime(0, 4); //!< T_SD = 4 * 130 ms
    constexpr uint32_t REPETITION_MS = catalogTime(0, 3);  //!< T_W = 3 * 130 ms
    constexpr uint32_t SHORT_PRESS_MS = 300;
    constexpr uint32_t LONG_PRESS_MS = 1000;
    constexpr uint32_t PAUSE_MS = 500;

    constexpr uint32_t BRIGHTER_BY_50 = 0x0A;   //!< brighter, step 2
    constexpr uint32_t BRIGHTER_BY_12_5 = 0x0C; //!< brighter, step 4
    constexpr uint32_t DARKER_BY_50 = 0x02;     //!< darker, step 2
    constexpr uint32_t DARKER_BY_25 = 0x03;     //!< darker, step 3
    constexpr uint32_t STEP_MASK = 0x07;

    bool isStop(uint32_t value)
    {
        return (value & STEP_MASK) == 0;
    }

    /** Input n rises and falls after the given time; the clock shows 0 at the rising edge. */
    void press(In8Device& dev, uint32_t input, uint32_t durationMs)
    {
        dev.setInput(input, true);
        dev.resetClock();
        dev.edgeAt(input, false, durationMs);
    }
} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// 4.7 DI dimming
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("DI-01 a short press switches on the falling edge", "[in8][katalog][di]")
{
    // Source: D p. 110 (time between switching and dimming)
    GIVEN("set B and object 0 is 0")
    {
        In8Device dev(In8Config::setB());

        WHEN("input 1 rises and falls after 300 ms")
        {
            press(dev, 1, SHORT_PRESS_MS);
            dev.runFor(PAUSE_MS);

            THEN("object 0 is 1 only at the falling edge, no dimming telegram")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == std::vector<uint32_t>{1});
                REQUIRE(dev.sentTimesOn(primaryObject(1)) == std::vector<uint32_t>{SHORT_PRESS_MS});
                REQUIRE(dev.sentOn(secondaryObject(1)).empty());
            }
        }
    }
}

SCENARIO("DI-02 one-hand dimming alternates the direction, the first after the power-up is brighter",
         "[in8][katalog][di]")
{
    // Source: assumption: alternating, the first after the power-up brighter
    GIVEN("set B")
    {
        In8Device dev(In8Config::setB());

        WHEN("input 1 is held for 1 s, twice")
        {
            press(dev, 1, LONG_PRESS_MS);
            dev.runFor(PAUSE_MS);
            const std::vector<uint32_t> first = dev.sentOn(secondaryObject(1));
            dev.clearSent();
            press(dev, 1, LONG_PRESS_MS);
            dev.runFor(PAUSE_MS);
            const std::vector<uint32_t> second = dev.sentOn(secondaryObject(1));

            THEN("the first dims brighter by 50 %, the second darker by 25 %")
            {
                REQUIRE(!first.empty());
                REQUIRE(first[0] == BRIGHTER_BY_50);
                REQUIRE(!second.empty());
                REQUIRE(second[0] == DARKER_BY_25);
            }
        }
    }
}

SCENARIO("DI-03 the falling edge after dimming sends stop", "[in8][katalog][di]")
{
    // Source: D p. 110, V 161909
    GIVEN("set B and input 1 is pressed for more than 520 ms")
    {
        In8Device dev(In8Config::setB());
        dev.setInput(1, true);
        dev.resetClock();
        dev.runUntil(SWITCH_OR_DIM_MS + 80);
        REQUIRE(dev.sentOn(secondaryObject(1)).size() == 1);
        dev.clearSent();

        WHEN("input 1 falls")
        {
            dev.setInput(1, false);

            THEN("object 8 is stop")
            {
                const std::vector<uint32_t> values = dev.sentOn(secondaryObject(1));
                REQUIRE(values.size() == 1);
                CAPTURE(values[0]);
                REQUIRE(isStop(values[0]));
                REQUIRE(dev.sentOn(primaryObject(1)).empty());
            }
        }
    }
}

SCENARIO("DI-04 brighter (ON) switches on at every short press", "[in8][katalog][di]")
{
    // Source: D p. 110, V 161882
    GIVEN("set B")
    {
        In8Device dev(In8Config::setB());

        WHEN("input 2 is pressed twice for 300 ms")
        {
            press(dev, 2, SHORT_PRESS_MS);
            const std::vector<uint32_t> firstTimes = dev.sentTimesOn(primaryObject(2));
            dev.runFor(PAUSE_MS);
            press(dev, 2, SHORT_PRESS_MS);

            THEN("object 1 is 1 twice, each at the falling edge")
            {
                REQUIRE(dev.sentOn(primaryObject(2)) == (std::vector<uint32_t>{1, 1}));
                REQUIRE(firstTimes == std::vector<uint32_t>{SHORT_PRESS_MS});
                REQUIRE(dev.sentTimesOn(primaryObject(2))[1] == SHORT_PRESS_MS);
            }
        }
    }
}

SCENARIO("DI-05 brighter with repetition and stop", "[in8][katalog][di]")
{
    // Source: D p. 110 (repetition, stop), V 162359/162360
    GIVEN("set B")
    {
        In8Device dev(In8Config::setB());

        WHEN("input 2 rises and falls at 1000 ms")
        {
            press(dev, 2, LONG_PRESS_MS);
            dev.runUntil(3000);

            THEN("object 9 is 0x0A at 520 and 910 ms, stop at 1000 ms, then nothing; no object 1")
            {
                const std::vector<uint32_t> values = dev.sentOn(secondaryObject(2));
                const std::vector<uint32_t> times = dev.sentTimesOn(secondaryObject(2));
                REQUIRE(values.size() == 3);
                REQUIRE(values[0] == BRIGHTER_BY_50);
                REQUIRE(values[1] == BRIGHTER_BY_50);
                CAPTURE(values[2]);
                REQUIRE(isStop(values[2]));
                CAPTURE(times[0], times[1]);
                REQUIRE(withinCatalogTolerance(times[0], SWITCH_OR_DIM_MS));
                REQUIRE(withinCatalogTolerance(times[1], SWITCH_OR_DIM_MS + REPETITION_MS));
                REQUIRE(times[2] == LONG_PRESS_MS);
                REQUIRE(dev.sentOn(primaryObject(2)).empty());
            }
        }
    }
}

SCENARIO("DI-06 darker (OFF) without repetition and without stop", "[in8][katalog][di]")
{
    // Source: D p. 110, V 161909
    GIVEN("set B")
    {
        In8Device dev(In8Config::setB());

        WHEN("input 3 is pressed shortly, then held for 1 s")
        {
            press(dev, 3, SHORT_PRESS_MS);
            dev.runFor(PAUSE_MS);
            const std::vector<uint32_t> shortPress = dev.sentOn(primaryObject(3));
            dev.clearSent();
            press(dev, 3, LONG_PRESS_MS);
            dev.runFor(LONG_PRESS_MS);

            THEN("short: object 2 is 0; long: object 10 is 0x03 at 520 ms, no repetition, no stop")
            {
                REQUIRE(shortPress == std::vector<uint32_t>{0});
                REQUIRE(dev.sentOn(secondaryObject(3)) == std::vector<uint32_t>{DARKER_BY_25});
                const uint32_t time = dev.sentTimesOn(secondaryObject(3))[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, SWITCH_OR_DIM_MS));
                REQUIRE(dev.sentOn(primaryObject(3)).empty());
            }
        }
    }
}

SCENARIO("DI-07 brighter (TOGGLE) toggles and dims brighter by 12.5 %", "[in8][katalog][di]")
{
    // Source: V wording ("heller (UM)")
    GIVEN("set B and object 3 is 0")
    {
        In8Device dev(In8Config::setB());

        WHEN("input 4 is pressed shortly twice, then held for 1 s")
        {
            press(dev, 4, SHORT_PRESS_MS);
            dev.runFor(PAUSE_MS);
            press(dev, 4, SHORT_PRESS_MS);
            dev.runFor(PAUSE_MS);
            press(dev, 4, LONG_PRESS_MS);

            THEN("object 3 is 1, then 0, then object 11 is 0x0C at 520 ms")
            {
                REQUIRE(dev.sentOn(primaryObject(4)) == (std::vector<uint32_t>{1, 0}));
                const std::vector<uint32_t> values = dev.sentOn(secondaryObject(4));
                REQUIRE(!values.empty());
                REQUIRE(values[0] == BRIGHTER_BY_12_5);
                const uint32_t time = dev.sentTimesOn(secondaryObject(4))[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, SWITCH_OR_DIM_MS));
            }
        }
    }
}

SCENARIO("DI-08 darker (TOGGLE) dims darker by 50 %", "[in8][katalog][di]")
{
    // Source: V wording
    GIVEN("set B")
    {
        In8Device dev(In8Config::setB());

        WHEN("input 5 is held for 1 s")
        {
            press(dev, 5, LONG_PRESS_MS);

            THEN("object 12 is 0x02 at 520 ms")
            {
                const std::vector<uint32_t> values = dev.sentOn(secondaryObject(5));
                REQUIRE(!values.empty());
                REQUIRE(values[0] == DARKER_BY_50);
                const uint32_t time = dev.sentTimesOn(secondaryObject(5))[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, SWITCH_OR_DIM_MS));
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.8 DS lock of dimming inputs
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("DS-01 lock begin toggles the switching object and the input ignores its edges", "[in8][katalog][ds]")
{
    // Source: D p. 115, V 162392
    GIVEN("set B and object 3 is 0")
    {
        In8Device dev(In8Config::setB());

        WHEN("object 19 receives 1, then input 4 is pressed shortly and long")
        {
            dev.receiveObject(lockObject(4), 1);
            const std::vector<uint32_t> atLock = dev.sentOn(primaryObject(4));
            dev.clearSent();
            press(dev, 4, SHORT_PRESS_MS);
            dev.runFor(PAUSE_MS);
            press(dev, 4, LONG_PRESS_MS);
            dev.runFor(PAUSE_MS);

            THEN("object 3 is 1, the edges send nothing")
            {
                REQUIRE(atLock == std::vector<uint32_t>{1});
                REQUIRE(dev.sentOn(primaryObject(4)).empty());
                REQUIRE(dev.sentOn(secondaryObject(4)).empty());
            }
        }
    }
}

SCENARIO("DS-02 lock end sends OFF", "[in8][katalog][ds]")
{
    // Source: D p. 115, V 162395
    GIVEN("set B after DS-01")
    {
        In8Device dev(In8Config::setB());
        dev.receiveObject(lockObject(4), 1);
        dev.clearSent();

        WHEN("object 19 receives 0")
        {
            dev.receiveObject(lockObject(4), 0);

            THEN("object 3 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(4)) == std::vector<uint32_t>{0});
            }
        }
    }
}

SCENARIO("DS-03 lock = 0: lock begin sends ON, lock end sends nothing", "[in8][katalog][ds]")
{
    // Source: D p. 115
    GIVEN("set B")
    {
        In8Device dev(In8Config::setB());

        WHEN("object 20 receives 0, then 1")
        {
            dev.receiveObject(lockObject(5), 0);
            const std::vector<uint32_t> atBegin = dev.sentOn(primaryObject(5));
            dev.clearSent();
            dev.receiveObject(lockObject(5), 1);

            THEN("object 4 is 1, then no telegram")
            {
                REQUIRE(atBegin == std::vector<uint32_t>{1});
                REQUIRE(dev.sentOn(primaryObject(5)).empty());
                REQUIRE(dev.sentOn(secondaryObject(5)).empty());
            }
        }
    }
}

SCENARIO("DS-04 a lock without reaction lets running dimming end", "[in8][katalog][ds][.][in8-abweichung]")
{
    // Source: D p. 115 ("no response": the operation runs to its end)
    // Deviation of the product: with a lock without reaction the edge and the periodic function of the input are
    // skipped (app_in8.cpp:50, 114): no repetition and no stop, the dimming object sends only 0x0A at 520 ms.
    GIVEN("set B, input 6 is pressed since 600 ms and dims")
    {
        In8Device dev(In8Config::setB());
        dev.setInput(6, true);
        dev.resetClock();
        dev.runUntil(600);
        REQUIRE(dev.sentOn(secondaryObject(6)) == std::vector<uint32_t>{BRIGHTER_BY_50});

        WHEN("object 21 receives 1 and input 6 falls at 1000 ms")
        {
            dev.receiveObject(lockObject(6), 1);
            dev.edgeAt(6, false, LONG_PRESS_MS);
            dev.runFor(PAUSE_MS);

            THEN("the dimming object is 0x0A also at 910 ms and stop at 1000 ms")
            {
                const std::vector<uint32_t> values = dev.sentOn(secondaryObject(6));
                const std::vector<uint32_t> times = dev.sentTimesOn(secondaryObject(6));
                REQUIRE(values.size() == 3);
                REQUIRE(values[1] == BRIGHTER_BY_50);
                CAPTURE(times[1]);
                REQUIRE(withinCatalogTolerance(times[1], SWITCH_OR_DIM_MS + REPETITION_MS));
                CAPTURE(values[2]);
                REQUIRE(isStop(values[2]));
                REQUIRE(times[2] == LONG_PRESS_MS);
            }
        }
    }
}

SCENARIO("DS-05 a lock with an action stops running dimming without a stop telegram", "[in8][katalog][ds]")
{
    // Source: D p. 115; assumption: abort without stop telegram, send only the lock command
    GIVEN("set B, input 4 is pressed since 600 ms and dims")
    {
        In8Device dev(In8Config::setB());
        dev.setInput(4, true);
        dev.resetClock();
        dev.runUntil(600);
        REQUIRE(dev.sentOn(secondaryObject(4)) == std::vector<uint32_t>{BRIGHTER_BY_12_5});
        dev.clearSent();

        WHEN("object 19 receives 1 and input 4 falls at 1000 ms")
        {
            dev.receiveObject(lockObject(4), 1);
            dev.edgeAt(4, false, LONG_PRESS_MS);
            dev.runFor(PAUSE_MS);

            THEN("object 3 toggles to 1, no further dimming telegram and no stop")
            {
                REQUIRE(dev.sentOn(primaryObject(4)) == std::vector<uint32_t>{1});
                REQUIRE(dev.sentOn(secondaryObject(4)).empty());
            }
        }
    }
}
