/*
 *  catalog_logic.cpp - Scenario catalogue out8, groups V (logic) and S (lock), parameter sets C and C2
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8_device.h"
#include "catch.hpp"

// Source D: Jung 2138.10 REG technical documentation (de_2138.10reg_td.pdf), catalogue pages as given per scenario.
// Set C: additional object 1 = OR on output 1, 2 = AND on output 2, 3 = AND with recirculation on output 3,
// 4 = lock of output 7 (begin: switch off, end: switch on, locked = 1).
// Set C2: additional object 1 = lock of output 1 (begin: on, end: off, locked = 0), 2 = lock of output 2 (no change),
// 3 = forced positioning of output 3, 4 = forced positioning of output 4.

SCENARIO("V-01 OR - logic object 1 switches output 1 on", "[out8][katalog][V]")
{
    // Source: D p. 296, 300
    GIVEN("set C, output 1 is an OR and the switching object is 0")
    {
        Out8Device dev(Out8Config::setC());
        REQUIRE_FALSE(dev.on(1));

        WHEN("logic object 1 receives 1")
        {
            dev.receiveAdditional(1, 1);

            THEN("output 1 is on")
            {
                REQUIRE(dev.on(1));
            }
        }
    }
}

SCENARIO("V-02 OR - logic object 1 going to 0 switches output 1 off", "[out8][katalog][V]")
{
    // Source: D p. 300
    GIVEN("set C and output 1 is on by logic object 1")
    {
        Out8Device dev(Out8Config::setC());
        dev.receiveAdditional(1, 1);
        REQUIRE(dev.on(1));

        WHEN("logic object 1 receives 0")
        {
            dev.receiveAdditional(1, 0);

            THEN("output 1 is off")
            {
                REQUIRE_FALSE(dev.on(1));
            }
        }
    }
}

SCENARIO("V-03 OR - switching ON switches output 1 on while logic object 1 is 0", "[out8][katalog][V]")
{
    // Source: D p. 300
    GIVEN("set C, output 1 is an OR and logic object 1 is 0")
    {
        Out8Device dev(Out8Config::setC());

        WHEN("switching object 1 receives ON")
        {
            dev.receiveSwitching(1, 1);

            THEN("output 1 is on")
            {
                REQUIRE(dev.on(1));
            }
        }
    }
}

SCENARIO("V-04 AND - output 2 follows logic object 2 without a new switching telegram", "[out8][katalog][V]")
{
    // Source: D p. 300
    GIVEN("set C, output 2 is an AND and logic object 2 is 0")
    {
        Out8Device dev(Out8Config::setC());

        WHEN("switching object 2 receives ON")
        {
            dev.receiveSwitching(2, 1);

            THEN("output 2 stays off")
            {
                REQUIRE_FALSE(dev.on(2));
            }

            AND_WHEN("logic object 2 then receives 1")
            {
                dev.receiveAdditional(2, 1);

                THEN("output 2 is on")
                {
                    REQUIRE(dev.on(2));
                }
            }
        }
    }
}

SCENARIO("V-05 AND - logic object 2 going to 0 switches output 2 off", "[out8][katalog][V]")
{
    // Source: D p. 300
    GIVEN("set C and output 2 (AND) is on")
    {
        Out8Device dev(Out8Config::setC());
        dev.receiveAdditional(2, 1);
        dev.receiveSwitching(2, 1);
        REQUIRE(dev.on(2));

        WHEN("logic object 2 receives 0")
        {
            dev.receiveAdditional(2, 0);

            THEN("output 2 is off")
            {
                REQUIRE_FALSE(dev.on(2));
            }
        }
    }
}

SCENARIO("V-06 AND with recirculation - only a new ON after logic object 3 = 1 switches output 3 on",
         "[out8][katalog][V]")
{
    // Source: D p. 300
    GIVEN("set C, output 3 is an AND with recirculation and logic object 3 is 0")
    {
        Out8Device dev(Out8Config::setC());

        WHEN("switching object 3 receives ON and then logic object 3 receives 1")
        {
            dev.receiveSwitching(3, 1);
            dev.receiveAdditional(3, 1);

            THEN("output 3 stays off")
            {
                REQUIRE_FALSE(dev.on(3));
            }

            AND_WHEN("switching object 3 receives a new ON")
            {
                dev.receiveSwitching(3, 1);

                THEN("output 3 is on")
                {
                    REQUIRE(dev.on(3));
                }
            }
        }
    }
}

SCENARIO("S-01 lock begin switches output 7 off", "[out8][katalog][S]")
{
    // Source: D p. 300 (function at the begin of the lock: switch off)
    GIVEN("set C and output 7 is on")
    {
        Out8Device dev(Out8Config::setC());
        dev.receiveSwitching(7, 1);
        REQUIRE(dev.on(7));

        WHEN("lock object 4 receives 1")
        {
            dev.receiveAdditional(4, 1);

            THEN("output 7 is off")
            {
                REQUIRE_FALSE(dev.on(7));
            }
        }
    }
}

SCENARIO("S-02 locked output 7 ignores switching ON", "[out8][katalog][S]")
{
    // Source: D p. 296 (function diagram: lock switch behind the switching object)
    GIVEN("set C and output 7 is locked and off")
    {
        Out8Device dev(Out8Config::setC());
        dev.receiveAdditional(4, 1);
        REQUIRE_FALSE(dev.on(7));

        WHEN("switching object 7 receives ON")
        {
            dev.receiveSwitching(7, 1);

            THEN("output 7 stays off")
            {
                REQUIRE_FALSE(dev.on(7));
            }
        }
    }
}

SCENARIO("S-03 lock end switches output 7 on", "[out8][katalog][S]")
{
    // Source: D p. 300 (function at the end of the lock: switch on)
    GIVEN("set C and output 7 is locked")
    {
        Out8Device dev(Out8Config::setC());
        dev.receiveAdditional(4, 1);

        WHEN("lock object 4 receives 0")
        {
            dev.receiveAdditional(4, 0);

            THEN("output 7 is on")
            {
                REQUIRE(dev.on(7));
            }
        }
    }
}

SCENARIO("S-04 lock polarity 0 - begin switches output 1 on end switches it off", "[out8][katalog][S]")
{
    // Source: D p. 300 (polarity, functions at begin and end of the lock)
    GIVEN("set C2, output 1 is off and its lock (locked = 0) is released")
    {
        Out8Device dev(Out8Config::setC2());
        // The lock object is released (1) before the scenario; the power-up value of an additional object is open
        // (catalogue question F5), so the released state is made explicit.
        dev.receiveAdditional(1, 1);
        REQUIRE_FALSE(dev.on(1));

        WHEN("lock object 1 receives 0")
        {
            dev.receiveAdditional(1, 0);

            THEN("output 1 is on")
            {
                REQUIRE(dev.on(1));
            }

            AND_WHEN("lock object 1 then receives 1")
            {
                dev.receiveAdditional(1, 1);

                THEN("output 1 is off")
                {
                    REQUIRE_FALSE(dev.on(1));
                }
            }
        }
    }
}

SCENARIO("S-05 lock without change keeps output 2 on", "[out8][katalog][S]")
{
    // Source: D p. 300 (function at the begin of the lock: no change)
    GIVEN("set C2 and output 2 is on")
    {
        Out8Device dev(Out8Config::setC2());
        dev.receiveSwitching(2, 1);
        REQUIRE(dev.on(2));

        WHEN("lock object 2 receives 1")
        {
            dev.receiveAdditional(2, 1);

            THEN("output 2 stays on")
            {
                REQUIRE(dev.on(2));
            }
        }
    }
}

SCENARIO("S-06 locked output 2 ignores switching OFF", "[out8][katalog][S]")
{
    // Source: D p. 296
    GIVEN("set C2 and output 2 is locked and on")
    {
        Out8Device dev(Out8Config::setC2());
        dev.receiveSwitching(2, 1);
        dev.receiveAdditional(2, 1);
        REQUIRE(dev.on(2));

        WHEN("switching object 2 receives OFF")
        {
            dev.receiveSwitching(2, 0);

            THEN("output 2 stays on")
            {
                REQUIRE(dev.on(2));
            }
        }
    }
}

SCENARIO("S-08 after the lock output 2 follows switching OFF again", "[out8][katalog][S]")
{
    // Source: D p. 296. The state after the end of the lock (S-07, interpretation) is not asserted here.
    GIVEN("set C2 and the lock of output 2 has ended while the switching object is 0")
    {
        Out8Device dev(Out8Config::setC2());
        dev.receiveSwitching(2, 1);
        dev.receiveAdditional(2, 1);
        dev.receiveSwitching(2, 0);
        dev.receiveAdditional(2, 0);

        WHEN("switching object 2 receives OFF")
        {
            dev.receiveSwitching(2, 0);

            THEN("output 2 is off")
            {
                REQUIRE_FALSE(dev.on(2));
            }
        }
    }
}

SCENARIO("S-07 lock without change - output 2 stays on when the lock ends while the switching object is 0",
         "[out8][katalog][S]")
{
    // Source: D p. 300 (function at the end of the lock: no change)
    GIVEN("set C2 and output 2 is locked and on, switching OFF was ignored (S-06)")
    {
        Out8Device dev(Out8Config::setC2());
        dev.receiveSwitching(2, 1);
        dev.receiveAdditional(2, 1);
        dev.receiveSwitching(2, 0);
        REQUIRE(dev.on(2));

        WHEN("lock object 2 receives 0")
        {
            dev.receiveAdditional(2, 0);

            THEN("output 2 stays on although switching object 2 is 0")
            {
                REQUIRE(dev.on(2));
            }
        }
    }
}

SCENARIO("S-09 lock begin on a locked output 7 that is off changes nothing", "[out8][katalog][S]")
{
    // Source: interpretation confirmed on 2026-11-13 (no page in D)
    GIVEN("set C and output 7 is locked and off")
    {
        Out8Device dev(Out8Config::setC());
        dev.receiveAdditional(4, 1);
        REQUIRE_FALSE(dev.on(7));
        dev.clearSent();

        WHEN("lock object 4 receives 1 again")
        {
            dev.receiveAdditional(4, 1);

            THEN("output 7 stays off and feedback 7 sends nothing")
            {
                REQUIRE_FALSE(dev.on(7));
                REQUIRE(dev.sentFeedback(7).empty());
            }
        }
    }
}

SCENARIO("S-10 lock of an opener - begin acts like switching OFF and end like switching ON", "[out8][katalog][S]")
{
    // Source: D p. 300; decision F6 of 2026-11-13: "switch off" at the begin of a lock acts like switching OFF
    GIVEN("set C4 and opener output 1 is on by switching ON, the contact is open")
    {
        Out8Device dev(Out8Config::setC4());
        dev.receiveSwitching(1, 1);
        REQUIRE_FALSE(dev.contactClosed(1));

        WHEN("lock object 1 receives 1")
        {
            dev.receiveAdditional(1, 1);

            THEN("output 1 is off, the contact is closed")
            {
                REQUIRE_FALSE(dev.on(1));
                REQUIRE(dev.contactClosed(1));
            }

            AND_WHEN("lock object 1 then receives 0")
            {
                dev.receiveAdditional(1, 0);

                THEN("output 1 is on, the contact is open")
                {
                    REQUIRE(dev.on(1));
                    REQUIRE_FALSE(dev.contactClosed(1));
                }
            }
        }
    }
}
