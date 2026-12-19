/*
 *  catalog_forced.cpp - Scenario catalogue out8, groups Z (forced positioning) and K (combinations),
 *                    sets C2, C3, C5, C6
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8_device.h"
#include "catch.hpp"

// Source D: Jung 2138.10 REG technical documentation (de_2138.10reg_td.pdf), pages as given per scenario.
// Forced positioning telegrams are 2 bit values "bit 1, bit 0": 0b11 priority on, 0b10 priority off, 0b00 and 0b01
// no priority (D p. 300, table).
// Set C2: additional object 3 = forced positioning of output 3. Set C3: additional object 1 = forced positioning
// of output 1 (on delay 1.3 s), 2 = OR on output 2 (on delay 1.3 s), 3 = lock of output 3 without change
// (off delay 1.3 s). Set C5: additional object 1 = OR on output 1 (off delay 1.3 s), 2 = AND on output 2 (on delay
// 1.3 s). Set C6: additional object 1 = OR on output 1, 2 = AND on output 2 (both timed function 2.6 s), 3 = OR on
// output 3 (timed function with on delay 1.3 s and duration 2.6 s); OFF switches off on all three.

SCENARIO("Z-01 forced positioning 11 switches output 3 on", "[out8][katalog][Z]")
{
    // Source: D p. 300
    GIVEN("set C2 and output 3 is off")
    {
        Out8Device dev(Out8Config::setC2());
        REQUIRE_FALSE(dev.on(3));

        WHEN("forced positioning object 3 receives 0b11")
        {
            dev.clearSent();
            dev.receiveAdditional(3, 0b11);

            THEN("output 3 is on and feedback 3 reports 1")
            {
                REQUIRE(dev.on(3));
                REQUIRE(dev.sentFeedback(3) == std::vector<uint32_t>{1});
            }
        }
    }
}

SCENARIO("Z-02 forced positioning 10 switches output 3 off", "[out8][katalog][Z]")
{
    // Source: D p. 300
    GIVEN("set C2 and output 3 is on by the switching object")
    {
        Out8Device dev(Out8Config::setC2());
        dev.receiveSwitching(3, 1);
        REQUIRE(dev.on(3));

        WHEN("forced positioning object 3 receives 0b10")
        {
            dev.clearSent();
            dev.receiveAdditional(3, 0b10);

            THEN("output 3 is off and feedback 3 reports 0")
            {
                REQUIRE_FALSE(dev.on(3));
                REQUIRE(dev.sentFeedback(3) == std::vector<uint32_t>{0});
            }
        }
    }
}

SCENARIO("Z-03 forced output 3 stays off on switching ON", "[out8][katalog][Z]")
{
    // Source: D p. 300 (switching telegrams are still evaluated internally, the output does not change)
    GIVEN("set C2 and output 3 is forced off after being on")
    {
        Out8Device dev(Out8Config::setC2());
        dev.receiveSwitching(3, 1);
        dev.receiveAdditional(3, 0b10);
        REQUIRE_FALSE(dev.on(3));

        WHEN("switching object 3 receives ON")
        {
            dev.receiveSwitching(3, 1);

            THEN("output 3 stays off")
            {
                REQUIRE_FALSE(dev.on(3));
            }
        }
    }
}

SCENARIO("Z-04 end of the forced positioning switches output 3 to the internal switching state", "[out8][katalog][Z]")
{
    // Source: D p. 300 (at the end of the forced positioning the current internal switching state is set)
    GIVEN("set C2 and output 3 is forced off while the internal switching state is ON")
    {
        Out8Device dev(Out8Config::setC2());
        dev.receiveSwitching(3, 1);
        dev.receiveAdditional(3, 0b10);
        dev.receiveSwitching(3, 1);
        REQUIRE_FALSE(dev.on(3));

        WHEN("forced positioning object 3 receives 0b00")
        {
            dev.clearSent();
            dev.receiveAdditional(3, 0b00);

            THEN("output 3 is on and feedback 3 reports 1")
            {
                REQUIRE(dev.on(3));
                REQUIRE(dev.sentFeedback(3) == std::vector<uint32_t>{1});
            }
        }
    }
}

SCENARIO("Z-05 forced positioning 01 has no priority output 3 follows the switching object", "[out8][katalog][Z]")
{
    // Source: D p. 300 (bit 0 has no meaning without priority)
    GIVEN("set C2 and output 3 is forced on, then the switching object receives OFF")
    {
        Out8Device dev(Out8Config::setC2());
        dev.receiveAdditional(3, 0b11);
        dev.receiveSwitching(3, 0);
        REQUIRE(dev.on(3));

        WHEN("forced positioning object 3 receives 0b01")
        {
            dev.receiveAdditional(3, 0b01);

            THEN("output 3 is off")
            {
                REQUIRE_FALSE(dev.on(3));
            }
        }
    }
}

SCENARIO("Z-07 on delay runs while the output is forced off the output is on after the forced positioning ends",
         "[out8][katalog][Z]")
{
    // Source: D p. 297, 300 (time function before forced positioning)
    GIVEN("set C3 and output 1 (on delay 1.3 s) is forced off")
    {
        Out8Device dev(Out8Config::setC3());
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

SCENARIO("Z-08 forced positioning of output 3 leaves the other outputs unchanged", "[out8][katalog][Z]")
{
    // Source: D p. 297 (a forced positioning object belongs to one output)
    GIVEN("set C2 and outputs 2, 5 and 8 are on")
    {
        Out8Device dev(Out8Config::setC2());
        dev.receiveSwitching(2, 1);
        dev.receiveSwitching(5, 1);
        dev.receiveSwitching(8, 1);
        const uint32_t before = dev.onMask();
        // Opener output 4 starts on after download (0x1F6)
        REQUIRE(before == 0x9A);

        WHEN("forced positioning object 3 receives 0b11")
        {
            dev.clearSent();
            dev.receiveAdditional(3, 0b11);

            THEN("only output 3 changes and only feedback 3 is sent")
            {
                REQUIRE(dev.onMask() == (before | 0x04));
                REQUIRE(dev.sentFeedback(3) == std::vector<uint32_t>{1});
            }
        }
    }
}

SCENARIO("K-01 OR with on delay - output 2 is on only after 1.3 s", "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the logic)
    GIVEN("set C3 and output 2 (OR, on delay 1.3 s) with logic object 2 at 0")
    {
        Out8Device dev(Out8Config::setC3());
        REQUIRE_FALSE(dev.on(2));

        WHEN("switching object 2 receives ON")
        {
            dev.receiveSwitching(2, 1);

            THEN("output 2 is off until 1.3 s have passed and on then")
            {
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1299);
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1);
                REQUIRE(dev.on(2));
            }
        }
    }
}

SCENARIO("K-02 OR with on delay - logic object 2 switches output 2 on at once", "[out8][katalog][K]")
{
    // Source: D p. 296 (the logic is behind the time function)
    GIVEN("set C3 and output 2 (OR, on delay 1.3 s) is off")
    {
        Out8Device dev(Out8Config::setC3());
        REQUIRE_FALSE(dev.on(2));

        WHEN("logic object 2 receives 1")
        {
            dev.receiveAdditional(2, 1);

            THEN("output 2 is on at once")
            {
                REQUIRE(dev.on(2));
            }
        }
    }
}

SCENARIO("K-03 lock after OFF - output 3 stays on when the lock starts before the off delay has run out",
         "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the lock switch)
    GIVEN("set C3 and output 3 (lock without change, off delay 1.3 s) is on")
    {
        Out8Device dev(Out8Config::setC3());
        dev.receiveSwitching(3, 1);
        REQUIRE(dev.on(3));

        WHEN("switching object 3 receives OFF and, before the delay has run out, lock object 3 receives 1")
        {
            dev.receiveSwitching(3, 0);
            dev.advanceTime(500);
            dev.receiveAdditional(3, 1);

            THEN("output 3 stays on, also after the delay")
            {
                REQUIRE(dev.on(3));
                dev.advanceTime(2000);
                REQUIRE(dev.on(3));
            }
        }
    }
}

SCENARIO("K-04 OR with off delay - output 1 stays on for 1.3 s after OFF", "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the logic)
    GIVEN("set C5, output 1 (OR, off delay 1.3 s) is on by switching ON and logic object 1 is 0")
    {
        Out8Device dev(Out8Config::setC5());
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

SCENARIO("K-05 AND with on delay - output 2 is on only after 1.3 s", "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the logic)
    GIVEN("set C5, output 2 (AND, on delay 1.3 s) is off and logic object 2 is 1")
    {
        Out8Device dev(Out8Config::setC5());
        dev.receiveAdditional(2, 1);
        REQUIRE_FALSE(dev.on(2));

        WHEN("switching object 2 receives ON")
        {
            dev.receiveSwitching(2, 1);

            THEN("output 2 is off until 1.3 s have passed and on then")
            {
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1299);
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1);
                REQUIRE(dev.on(2));
            }
        }
    }
}

SCENARIO("K-06 AND with on delay - logic object 2 = 1 during the delay does not switch output 2 on early",
         "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the logic)
    GIVEN("set C5, output 2 (AND, on delay 1.3 s) is off and logic object 2 is 0")
    {
        Out8Device dev(Out8Config::setC5());
        REQUIRE_FALSE(dev.on(2));

        WHEN("switching object 2 receives ON and 0.5 s later logic object 2 receives 1")
        {
            dev.receiveSwitching(2, 1);
            dev.advanceTime(500);
            dev.receiveAdditional(2, 1);

            THEN("output 2 stays off until 1.3 s have passed since the ON and is on then")
            {
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(799);
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1);
                REQUIRE(dev.on(2));
            }
        }
    }
}

SCENARIO("K-07 OR with timed function - output 1 is on at once and off after 2.6 s", "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the logic); assumption: the timed function only
    // sees the switching object, the logic works on its output
    GIVEN("set C6, output 1 (OR, timed function 2.6 s) is off and logic object 1 is 0")
    {
        Out8Device dev(Out8Config::setC6());
        REQUIRE_FALSE(dev.on(1));

        WHEN("switching object 1 receives ON")
        {
            dev.receiveSwitching(1, 1);

            THEN("output 1 is on at once and off 2.6 s after the ON")
            {
                REQUIRE(dev.on(1));
                dev.advanceTime(2599);
                REQUIRE(dev.on(1));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(1));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(1));
            }
        }
    }
}

SCENARIO("K-08 OR with timed function - logic object 1 = 1 keeps output 1 on beyond the 2.6 s", "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the logic); assumption: the timed function only
    // sees the switching object, the logic works on its output
    GIVEN("set C6, output 1 (OR, timed function 2.6 s) is off and logic object 1 is 0")
    {
        Out8Device dev(Out8Config::setC6());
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

SCENARIO("K-09 OR with timed function - ON while logic object 1 = 1 starts the 2.6 s", "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the logic); assumption: the timed function only
    // sees the switching object, the logic works on its output
    GIVEN("set C6, output 1 (OR, timed function 2.6 s) is on by logic object 1 = 1")
    {
        Out8Device dev(Out8Config::setC6());
        dev.receiveAdditional(1, 1);
        REQUIRE(dev.on(1));

        WHEN("switching object 1 receives ON and 1 s later logic object 1 = 0")
        {
            dev.receiveSwitching(1, 1);

            THEN("output 1 stays on until 2.6 s after the ON and is off then")
            {
                REQUIRE(dev.on(1));
                dev.advanceTime(999);
                REQUIRE(dev.on(1));
                dev.advanceTime(1); // 1 s after the ON
                dev.receiveAdditional(1, 0);
                REQUIRE(dev.on(1));
                dev.advanceTime(1599);
                REQUIRE(dev.on(1));
                dev.advanceTime(1); // 2.6 s after the ON
                REQUIRE_FALSE(dev.on(1));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(1));
            }
        }
    }
}

SCENARIO("K-10 AND with timed function - logic object 2 = 1 switches output 2 on until 2.6 s after the ON",
         "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the logic); assumption: the timed function only
    // sees the switching object, the logic works on its output
    GIVEN("set C6, output 2 (AND, timed function 2.6 s) is off and logic object 2 is 0")
    {
        Out8Device dev(Out8Config::setC6());
        REQUIRE_FALSE(dev.on(2));

        WHEN("switching object 2 receives ON and 1 s later logic object 2 = 1")
        {
            dev.receiveSwitching(2, 1);

            THEN("output 2 is off first, on with the logic object and off 2.6 s after the ON")
            {
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(999);
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1); // 1 s after the ON
                dev.receiveAdditional(2, 1);
                REQUIRE(dev.on(2));
                dev.advanceTime(1599);
                REQUIRE(dev.on(2));
                dev.advanceTime(1); // 2.6 s after the ON
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(2));
            }
        }
    }
}

SCENARIO("K-11 AND with timed function - logic object 2 = 1 after the 2.6 s keeps output 2 off", "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the logic); assumption: the timed function only
    // sees the switching object, the logic works on its output
    GIVEN("set C6, output 2 (AND, timed function 2.6 s) is off and logic object 2 is 0")
    {
        Out8Device dev(Out8Config::setC6());
        REQUIRE_FALSE(dev.on(2));

        WHEN("switching object 2 receives ON and 3 s later logic object 2 = 1")
        {
            dev.receiveSwitching(2, 1);

            THEN("output 2 stays off")
            {
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(2600); // 2.6 s after the ON, end of the timed function
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(399);
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1); // 3 s after the ON
                dev.receiveAdditional(2, 1);
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(2));
            }
        }
    }
}

SCENARIO("K-12 AND with timed function - OFF ends the timed function while output 2 is off", "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the logic); assumption: the timed function only
    // sees the switching object, the logic works on its output
    GIVEN("set C6, output 2 (AND, timed function 2.6 s, OFF switches off) is off and logic object 2 is 0")
    {
        Out8Device dev(Out8Config::setC6());
        REQUIRE_FALSE(dev.on(2));

        WHEN("switching object 2 receives ON, 0.5 s later OFF and 1 s after the ON logic object 2 = 1")
        {
            dev.receiveSwitching(2, 1);

            THEN("output 2 stays off")
            {
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(499);
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1); // 0.5 s after the ON
                dev.receiveSwitching(2, 0);
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(499);
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1); // 1 s after the ON
                dev.receiveAdditional(2, 1);
                REQUIRE_FALSE(dev.on(2));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(2));
            }
        }
    }
}

SCENARIO("K-13 OR with timed function and on delay - output 3 stays on until 3.9 s after the ON", "[out8][katalog][K]")
{
    // Source: D p. 296 (function diagram: time function before the logic); assumption: the timed function only
    // sees the switching object, the logic works on its output
    GIVEN("set C6, output 3 (OR, timed function with on delay 1.3 s and duration 2.6 s) is on by logic object 3 = 1")
    {
        Out8Device dev(Out8Config::setC6());
        dev.receiveAdditional(3, 1);
        REQUIRE(dev.on(3));

        WHEN("switching object 3 receives ON and 2 s later logic object 3 = 0")
        {
            dev.receiveSwitching(3, 1);

            THEN("output 3 stays on until 3.9 s (1.3 s + 2.6 s) after the ON and is off then")
            {
                REQUIRE(dev.on(3));
                dev.advanceTime(1299);
                REQUIRE(dev.on(3));
                dev.advanceTime(1); // 1.3 s after the ON, end of the on delay
                REQUIRE(dev.on(3));
                dev.advanceTime(699);
                REQUIRE(dev.on(3));
                dev.advanceTime(1); // 2 s after the ON
                dev.receiveAdditional(3, 0);
                REQUIRE(dev.on(3));
                dev.advanceTime(1899);
                REQUIRE(dev.on(3));
                dev.advanceTime(1); // 3.9 s after the ON
                REQUIRE_FALSE(dev.on(3));
                dev.advanceTime(1);
                REQUIRE_FALSE(dev.on(3));
            }
        }
    }
}

SCENARIO("Z-03a forced output 3 sends no feedback on switching ON", "[out8][katalog][Z]")
{
    // Source: assumption (no page in D), continues Z-03
    GIVEN("set C2 and output 3 is forced off")
    {
        Out8Device dev(Out8Config::setC2());
        dev.receiveSwitching(3, 1);
        dev.receiveAdditional(3, 0b10);
        REQUIRE_FALSE(dev.on(3));
        dev.clearSent();

        WHEN("switching object 3 receives ON")
        {
            dev.receiveSwitching(3, 1);

            THEN("output 3 stays off and feedback 3 sends nothing")
            {
                REQUIRE_FALSE(dev.on(3));
                REQUIRE(dev.sentFeedback(3).empty());
            }
        }
    }
}

SCENARIO("Z-06 forced positioning 11 opens the contact of the opener output 4", "[out8][katalog][Z]")
{
    // Source: assumption (no page in D): "on" of an opener is an open contact, as with
    // switching ON (G-03)
    GIVEN("set C2 and opener output 4 is off")
    {
        Out8Device dev(Out8Config::setC2());
        // Opener output 4 starts on after download (0x1F6), so it is switched off first
        dev.receiveSwitching(4, 0);
        REQUIRE_FALSE(dev.on(4));

        WHEN("forced positioning object 4 receives 0b11")
        {
            dev.receiveAdditional(4, 0b11);

            THEN("the contact of output 4 is open")
            {
                REQUIRE_FALSE(dev.contactClosed(4));
                REQUIRE(dev.on(4));
            }
        }
    }
}
