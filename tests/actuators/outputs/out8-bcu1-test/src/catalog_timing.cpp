/*
 *  catalog_timing.cpp - Scenario catalogue out8, group T (time functions), parameter set B
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8_device.h"
#include "catch.hpp"

// Source D: Jung 2138.10 REG technical documentation (de_2138.10reg_td.pdf), catalogue pages as given per scenario.
// Time = base * factor, in set B 130 ms * 10 = 1.3 s and 130 ms * 20 = 2.6 s. The simulated time is exact: a time
// function has not run out 1 ms before its time and has run out at its time.

SCENARIO("T-01 on delay - output 1 is on after 1.3 s", "[out8][katalog][T]")
{
    // Source: D p. 298 (time = base * factor)
    GIVEN("set B and output 1 (on delay 1.3 s) is off")
    {
        Out8Device dev(Out8Config::setB());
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

SCENARIO("T-02 on delay - switching OFF switches output 1 off at once", "[out8][katalog][T]")
{
    // Source: D p. 298
    GIVEN("set B and output 1 (on delay 1.3 s) is on")
    {
        Out8Device dev(Out8Config::setB());
        dev.receiveSwitching(1, 1);
        dev.advanceTime(1300);
        REQUIRE(dev.on(1));

        WHEN("switching object 1 receives OFF")
        {
            dev.receiveSwitching(1, 0);

            THEN("output 1 is off at once")
            {
                REQUIRE_FALSE(dev.on(1));
            }
        }
    }
}

SCENARIO("T-03 off delay - output 2 is on at once and off 1.3 s after OFF", "[out8][katalog][T]")
{
    // Source: D p. 298
    GIVEN("set B and output 2 (off delay 1.3 s) is off")
    {
        Out8Device dev(Out8Config::setB());
        REQUIRE_FALSE(dev.on(2));

        WHEN("switching object 2 receives ON")
        {
            dev.receiveSwitching(2, 1);

            THEN("output 2 is on at once")
            {
                REQUIRE(dev.on(2));
            }

            AND_WHEN("switching object 2 then receives OFF")
            {
                dev.receiveSwitching(2, 0);

                THEN("output 2 stays on for 1.3 s and is off then")
                {
                    REQUIRE(dev.on(2));
                    dev.advanceTime(1299);
                    REQUIRE(dev.on(2));
                    dev.advanceTime(1);
                    REQUIRE_FALSE(dev.on(2));
                }
            }
        }
    }
}

SCENARIO("T-04 on and off delay - output 3 is on after 1.3 s and off 2.6 s after OFF", "[out8][katalog][T]")
{
    // Source: D p. 298, 299
    GIVEN("set B and output 3 (on delay 1.3 s, off delay 2.6 s) is off")
    {
        Out8Device dev(Out8Config::setB());
        REQUIRE_FALSE(dev.on(3));

        WHEN("switching object 3 receives ON")
        {
            dev.receiveSwitching(3, 1);

            THEN("output 3 is on after 1.3 s")
            {
                dev.advanceTime(1299);
                REQUIRE_FALSE(dev.on(3));
                dev.advanceTime(1);
                REQUIRE(dev.on(3));
            }

            AND_WHEN("switching object 3 receives OFF later")
            {
                dev.advanceTime(1300);
                REQUIRE(dev.on(3));
                dev.receiveSwitching(3, 0);

                THEN("output 3 is off 2.6 s after the OFF")
                {
                    REQUIRE(dev.on(3));
                    dev.advanceTime(2599);
                    REQUIRE(dev.on(3));
                    dev.advanceTime(1);
                    REQUIRE_FALSE(dev.on(3));
                }
            }
        }
    }
}

SCENARIO("T-08 timed function - switching OFF switches output 4 off at once", "[out8][katalog][T]")
{
    // Source: D p. 299 (timed function, reaction to an OFF telegram: switch off)
    GIVEN("set B and output 4 (timed function without on delay, OFF switches off) is on with the time running")
    {
        Out8Device dev(Out8Config::setB());
        dev.receiveSwitching(4, 1);
        REQUIRE(dev.on(4));

        WHEN("switching object 4 receives OFF")
        {
            dev.advanceTime(500);
            dev.receiveSwitching(4, 0);

            THEN("output 4 is off at once")
            {
                REQUIRE_FALSE(dev.on(4));
            }
        }
    }
}

SCENARIO("T-09 timed function - switching OFF is ignored by output 5 until the time has run out", "[out8][katalog][T]")
{
    // Source: D p. 299 (timed function, reaction to an OFF telegram: ignore)
    GIVEN("set B and output 5 (timed function without on delay, OFF ignored) is on with the time running")
    {
        Out8Device dev(Out8Config::setB());
        dev.receiveSwitching(5, 1);
        REQUIRE(dev.on(5));

        WHEN("switching object 5 receives OFF")
        {
            dev.advanceTime(500);
            dev.receiveSwitching(5, 0);

            THEN("output 5 stays on until the 2.6 s of the time function have passed")
            {
                REQUIRE(dev.on(5));
                dev.advanceTime(2099);
                REQUIRE(dev.on(5));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(5));
            }
        }
    }
}

SCENARIO("T-11 feedback 1 follows the switching of the output not the telegram", "[out8][katalog][T]")
{
    // Source: D p. 295 (function diagram: feedback is taken behind the time function)
    GIVEN("set B and output 1 (on delay 1.3 s) is off")
    {
        Out8Device dev(Out8Config::setB());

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

SCENARIO("T-05 on delay with time base 1.0 s - output 7 is on after 3.12 s", "[out8][katalog][T]")
{
    // Source: D p. 298; set value of decision F2 of 2026-11-13: 130 ms * 2^3 * 3 = 3.12 s
    GIVEN("set B and output 7 (on delay 3 x 1.04 s) is off")
    {
        Out8Device dev(Out8Config::setB());
        REQUIRE_FALSE(dev.on(7));

        WHEN("switching object 7 receives ON")
        {
            dev.receiveSwitching(7, 1);

            THEN("output 7 is off 1 ms before 3.12 s and on at 3.12 s")
            {
                REQUIRE_FALSE(dev.on(7));
                dev.advanceTime(3119);
                REQUIRE_FALSE(dev.on(7));
                dev.advanceTime(1);
                REQUIRE(dev.on(7));
            }
        }
    }
}

SCENARIO("T-06 on delay - switching OFF before it has run out keeps output 1 off", "[out8][katalog][T]")
{
    // Source: interpretation confirmed on 2026-11-13 (no page in D)
    GIVEN("set B and the on delay of output 1 is running")
    {
        Out8Device dev(Out8Config::setB());
        dev.receiveSwitching(1, 1);
        dev.advanceTime(500);
        REQUIRE_FALSE(dev.on(1));

        WHEN("switching object 1 receives OFF before the 1.3 s have run out")
        {
            dev.receiveSwitching(1, 0);

            THEN("output 1 stays off, also after the time would have run out")
            {
                REQUIRE_FALSE(dev.on(1));
                dev.advanceTime(800);
                REQUIRE_FALSE(dev.on(1));
                dev.advanceTime(5000);
                REQUIRE_FALSE(dev.on(1));
            }
        }
    }
}

SCENARIO("T-07 timed function - output 4 is on at once and off after 2.6 s", "[out8][katalog][T]")
{
    // Source: D p. 298 (name of the function), V (timed function without on delay, duration 130 ms * 20)
    GIVEN("set B and output 4 (timed function without on delay) is off")
    {
        Out8Device dev(Out8Config::setB());
        REQUIRE_FALSE(dev.on(4));

        WHEN("switching object 4 receives ON")
        {
            dev.receiveSwitching(4, 1);

            THEN("output 4 is on at once and off by itself after 2.6 s")
            {
                REQUIRE(dev.on(4));
                dev.advanceTime(2599);
                REQUIRE(dev.on(4));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(4));
            }
        }
    }
}

SCENARIO("T-10 timed function with on delay - output 6 is on after 1.3 s and off 2.6 s later", "[out8][katalog][T]")
{
    // Source: D p. 298, V (timed function with on delay 130 ms * 10 and duration 130 ms * 20)
    GIVEN("set B and output 6 (timed function with on delay) is off")
    {
        Out8Device dev(Out8Config::setB());
        REQUIRE_FALSE(dev.on(6));

        WHEN("switching object 6 receives ON")
        {
            dev.receiveSwitching(6, 1);

            THEN("output 6 is on after 1.3 s and off after a further 2.6 s")
            {
                REQUIRE_FALSE(dev.on(6));
                dev.advanceTime(1299);
                REQUIRE_FALSE(dev.on(6));
                dev.advanceTime(1);
                REQUIRE(dev.on(6));
                dev.advanceTime(2599);
                REQUIRE(dev.on(6));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(6));
            }
        }
    }
}

SCENARIO("T-12 timed function with on delay - OFF during the on delay keeps output 6 off", "[out8][katalog][T]")
{
    // Source: catalogue section 8, as T-06; applies to "OFF switches off"
    GIVEN("set B and output 6 (timed function with on delay, OFF switches off) is off")
    {
        Out8Device dev(Out8Config::setB());
        REQUIRE_FALSE(dev.on(6));

        WHEN("switching object 6 receives ON and 0.5 s later OFF")
        {
            dev.receiveSwitching(6, 1);

            THEN("output 6 stays off, also 1.3 s and 3.9 s after the ON")
            {
                REQUIRE_FALSE(dev.on(6));
                dev.advanceTime(499);
                REQUIRE_FALSE(dev.on(6));
                dev.advanceTime(1); // 0.5 s after the ON
                dev.receiveSwitching(6, 0);
                REQUIRE_FALSE(dev.on(6));
                dev.advanceTime(799);
                REQUIRE_FALSE(dev.on(6));
                dev.advanceTime(1); // 1.3 s after the ON
                REQUIRE_FALSE(dev.on(6));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(6));
                dev.advanceTime(2598);
                REQUIRE_FALSE(dev.on(6));
                dev.advanceTime(1); // 3.9 s after the ON
                REQUIRE_FALSE(dev.on(6));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(6));
            }
        }
    }
}
