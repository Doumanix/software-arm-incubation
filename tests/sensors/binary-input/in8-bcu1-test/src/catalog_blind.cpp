/*
 *  catalog_blind.cpp - Scenario catalogue in8, groups J (blind) and JS (lock of blind inputs), set C
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in8_device.h"
#include "catch.hpp"

// Source D: Jung technical documentation en_2114reg_2118reg_2126reg_td.pdf, pages as given per scenario.
// Source V: ETS product database ets2.vd_ of the Jung 2118, parameter IDs as given per scenario.
// Set C: short-long-short (SLS) on inputs 1 (DOWN), 2 (UP), 3 (TOGGLE), 6 and 7 (DOWN); long-short (LS) on inputs
// 4 (DOWN), 5 (TOGGLE) and 8 (DOWN). Input 6 locked = 1, begin DOWN, end UP; input 7 locked = 0, begin TOGGLE;
// input 8 locked = 1 without begin and end. Object values after DPT 1.008: UP = 0, DOWN = 1. Object c is the short
// time (step) object, object 8 + c the long time (move) object. Time 0 is the rising edge.

namespace
{
    constexpr unsigned ShortLongMs = catalogTime(0, 4); //!< T1 = 4 * 130 ms
    constexpr unsigned SlatMs = catalogTime(0, 20);     //!< T2 = 20 * 130 ms
    constexpr unsigned Up = 0;
    constexpr unsigned Down = 1;

    /** Input n rises and falls after the given time; the clock shows 0 at the rising edge. */
    void press(In8Device& dev, unsigned input, unsigned durationMs)
    {
        dev.setInput(input, true);
        dev.resetClock();
        dev.edgeAt(input, false, durationMs);
    }
} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// 4.9 J blind
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("J-01 SLS: a short press sends only the step", "[in8][katalog][j]")
{
    // Source: D p. 110 (SLS, time between short and long); catalogue 4.9 J-01
    GIVEN("set C")
    {
        In8Device dev(In8Config::setC());

        WHEN("input 1 rises and falls at 300 ms")
        {
            press(dev, 1, 300);
            dev.runUntil(4000);

            THEN("object 0 is 1 at 0, nothing else")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == std::vector<unsigned>{Down});
                REQUIRE(dev.sentTimesOn(primaryObject(1)) == std::vector<unsigned>{0});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("J-02 SLS: a long press moves, the release within the slat time stops", "[in8][katalog][j]")
{
    // Source: D p. 110; catalogue 4.9 J-02
    GIVEN("set C")
    {
        In8Device dev(In8Config::setC());

        WHEN("input 1 rises and falls at 1 s")
        {
            press(dev, 1, 1000);
            dev.runUntil(4000);

            THEN("object 0 is 1 at 0, object 8 is 1 at 520 ms, object 0 is 1 at 1 s (stop)")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == (std::vector<unsigned>{Down, Down}));
                REQUIRE(dev.sentTimesOn(primaryObject(1)) == (std::vector<unsigned>{0, 1000}));
                REQUIRE(dev.sentOn(secondaryObject(1)) == std::vector<unsigned>{Down});
                const unsigned time = dev.sentTimesOn(secondaryObject(1))[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, ShortLongMs));
            }
        }
    }
}

SCENARIO("J-03 SLS: a release after the slat time sends nothing", "[in8][katalog][j]")
{
    // Source: D p. 110 (slat time); catalogue 4.9 J-03. T1 + T2 = 3.12 s.
    GIVEN("set C")
    {
        In8Device dev(In8Config::setC());

        WHEN("input 1 rises and falls at 4 s")
        {
            press(dev, 1, 4000);
            dev.runFor(1000);

            THEN("object 0 is 1, object 8 is 1 at 520 ms, nothing at 4 s")
            {
                REQUIRE(ShortLongMs + SlatMs < 4000);
                REQUIRE(dev.sentOn(primaryObject(1)) == std::vector<unsigned>{Down});
                REQUIRE(dev.sentTimesOn(primaryObject(1)) == std::vector<unsigned>{0});
                REQUIRE(dev.sentOn(secondaryObject(1)) == std::vector<unsigned>{Down});
                const unsigned time = dev.sentTimesOn(secondaryObject(1))[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, ShortLongMs));
            }
        }
    }
}

SCENARIO("J-04 SLS UP sends 0 on both objects", "[in8][katalog][j]")
{
    // Source: V 162220, DPT 1.008; catalogue 4.9 J-04
    GIVEN("set C")
    {
        In8Device dev(In8Config::setC());

        WHEN("input 2 rises and falls at 1 s")
        {
            press(dev, 2, 1000);
            dev.runUntil(4000);

            THEN("object 1 is 0, object 9 is 0 at 520 ms, object 1 is 0 at 1 s")
            {
                REQUIRE(dev.sentOn(primaryObject(2)) == (std::vector<unsigned>{Up, Up}));
                REQUIRE(dev.sentTimesOn(primaryObject(2)) == (std::vector<unsigned>{0, 1000}));
                REQUIRE(dev.sentOn(secondaryObject(2)) == std::vector<unsigned>{Up});
                const unsigned time = dev.sentTimesOn(secondaryObject(2))[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, ShortLongMs));
            }
        }
    }
}

SCENARIO("J-05 SLS TOGGLE changes the direction against the long time object", "[in8][katalog][j]")
{
    // Source: V 162220 (TOGGLE); catalogue 4.9 J-05
    GIVEN("set C and object 10 is 1")
    {
        In8Device dev(In8Config::setC());
        dev.receiveObject(secondaryObject(3), Down);
        dev.clearSent();

        WHEN("input 3 rises and falls at 1 s, twice")
        {
            press(dev, 3, 1000);
            dev.runUntil(4000);
            const std::vector<unsigned> firstShort = dev.sentOn(primaryObject(3));
            const std::vector<unsigned> firstLong = dev.sentOn(secondaryObject(3));
            dev.clearSent();
            press(dev, 3, 1000);
            dev.runUntil(4000);

            THEN("all telegrams are 0 the first time and 1 the second time")
            {
                REQUIRE(firstShort == (std::vector<unsigned>{Up, Up}));
                REQUIRE(firstLong == std::vector<unsigned>{Up});
                REQUIRE(dev.sentOn(primaryObject(3)) == (std::vector<unsigned>{Down, Down}));
                REQUIRE(dev.sentOn(secondaryObject(3)) == std::vector<unsigned>{Down});
            }
        }
    }
}

SCENARIO("J-06 LS: the rising edge moves, the release within the slat time stops", "[in8][katalog][j]")
{
    // Source: D p. 110 (LS, slat time); catalogue 4.9 J-06
    GIVEN("set C")
    {
        In8Device dev(In8Config::setC());

        WHEN("input 4 rises and falls at 1 s")
        {
            press(dev, 4, 1000);
            dev.runUntil(4000);

            THEN("object 11 is 1 at 0, object 3 is 1 at 1 s")
            {
                REQUIRE(dev.sentOn(secondaryObject(4)) == std::vector<unsigned>{Down});
                REQUIRE(dev.sentTimesOn(secondaryObject(4)) == std::vector<unsigned>{0});
                REQUIRE(dev.sentOn(primaryObject(4)) == std::vector<unsigned>{Down});
                REQUIRE(dev.sentTimesOn(primaryObject(4)) == std::vector<unsigned>{1000});
            }
        }
    }
}

SCENARIO("J-07 LS: a release after the slat time sends nothing", "[in8][katalog][j]")
{
    // Source: D p. 110; catalogue 4.9 J-07
    GIVEN("set C")
    {
        In8Device dev(In8Config::setC());

        WHEN("input 4 rises and falls at 3 s")
        {
            press(dev, 4, 3000);
            dev.runFor(1000);

            THEN("object 11 is 1 at 0, nothing at 3 s")
            {
                REQUIRE(SlatMs < 3000);
                REQUIRE(dev.sentOn(secondaryObject(4)) == std::vector<unsigned>{Down});
                REQUIRE(dev.sentTimesOn(secondaryObject(4)) == std::vector<unsigned>{0});
                REQUIRE(dev.sentOn(primaryObject(4)).empty());
            }
        }
    }
}

SCENARIO("J-08 LS TOGGLE changes the direction at every press", "[in8][katalog][j]")
{
    // Source: V 162220; catalogue 4.9 J-08
    GIVEN("set C and object 12 is 0")
    {
        In8Device dev(In8Config::setC());

        WHEN("input 5 rises and falls at 1 s, twice")
        {
            press(dev, 5, 1000);
            dev.runUntil(4000);
            const std::vector<unsigned> firstLong = dev.sentOn(secondaryObject(5));
            const std::vector<unsigned> firstShort = dev.sentOn(primaryObject(5));
            dev.clearSent();
            press(dev, 5, 1000);
            dev.runUntil(4000);

            THEN("object 12 is 1 and object 4 is 1, then object 12 is 0 and object 4 is 0")
            {
                REQUIRE(firstLong == std::vector<unsigned>{Down});
                REQUIRE(firstShort == std::vector<unsigned>{Down});
                REQUIRE(dev.sentOn(secondaryObject(5)) == std::vector<unsigned>{Up});
                REQUIRE(dev.sentOn(primaryObject(5)) == std::vector<unsigned>{Up});
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.10 JS lock of blind inputs
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("JS-01 lock begin moves DOWN and the input ignores its edges", "[in8][katalog][js][.][in8-abweichung]")
{
    // Source: D p. 115, V 163328; catalogue 4.10 JS-01
    // Deviation of the product: jaloLock() sends 1 for UP and 0 for DOWN at the lock begin (jalo.cpp:121); object 13 is
    // 0.
    GIVEN("set C")
    {
        In8Device dev(In8Config::setC());

        WHEN("object 21 receives 1, then input 6 rises and falls")
        {
            dev.receiveObject(lockObject(6), 1);
            const std::vector<unsigned> atLock = dev.sentOn(secondaryObject(6));
            dev.clearSent();
            press(dev, 6, 1000);
            dev.runUntil(4000);

            THEN("object 13 is 1 (DOWN), the edges send nothing")
            {
                REQUIRE(atLock == std::vector<unsigned>{Down});
                REQUIRE(dev.sentOn(primaryObject(6)).empty());
                REQUIRE(dev.sentOn(secondaryObject(6)).empty());
            }
        }
    }
}

SCENARIO("JS-02 lock end moves UP", "[in8][katalog][js][.][in8-abweichung]")
{
    // Source: D p. 115, V 163329; catalogue 4.10 JS-02
    // Deviation of the product: jaloLock() sends 1 for UP at the lock end (jalo.cpp:140); object 13 is 1.
    GIVEN("set C after JS-01")
    {
        In8Device dev(In8Config::setC());
        dev.receiveObject(lockObject(6), 1);
        dev.clearSent();

        WHEN("object 21 receives 0")
        {
            dev.receiveObject(lockObject(6), 0);

            THEN("object 13 is 0 (UP)")
            {
                REQUIRE(dev.sentOn(secondaryObject(6)) == std::vector<unsigned>{Up});
            }
        }
    }
}

SCENARIO("JS-03 lock = 0: lock begin toggles, lock end sends nothing", "[in8][katalog][js]")
{
    // Source: D p. 115; catalogue 4.10 JS-03
    GIVEN("set C and object 14 is 0")
    {
        In8Device dev(In8Config::setC());

        WHEN("object 22 receives 0, then 1")
        {
            dev.receiveObject(lockObject(7), 0);
            const std::vector<unsigned> atBegin = dev.sentOn(secondaryObject(7));
            dev.clearSent();
            dev.receiveObject(lockObject(7), 1);

            THEN("object 14 is 1, then nothing")
            {
                REQUIRE(atBegin == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(primaryObject(7)).empty());
                REQUIRE(dev.sentOn(secondaryObject(7)).empty());
            }
        }
    }
}

SCENARIO("JS-04 a lock without reaction lets the running step end", "[in8][katalog][js][.][in8-abweichung]")
{
    // Source: D p. 115 ("no response"); catalogue 4.10 JS-04
    // Deviation of the product: with a lock without reaction the edge of the input is skipped (app_in8.cpp:50); the
    // falling edge sends no stop on object 7.
    GIVEN("set C and input 8 rises (object 15 is 1)")
    {
        In8Device dev(In8Config::setC());
        dev.setInput(8, true);
        dev.resetClock();
        REQUIRE(dev.sentOn(secondaryObject(8)) == std::vector<unsigned>{Down});
        dev.clearSent();

        WHEN("object 23 receives 1 at 0.5 s and input 8 falls at 1 s")
        {
            dev.runUntil(500);
            dev.receiveObject(lockObject(8), 1);
            dev.edgeAt(8, false, 1000);
            dev.runFor(1000);

            THEN("object 7 is 1 at 1 s (the stop runs to its end)")
            {
                REQUIRE(dev.sentOn(primaryObject(8)) == std::vector<unsigned>{Down});
                REQUIRE(dev.sentTimesOn(primaryObject(8)) == std::vector<unsigned>{1000});
            }
        }
    }
}
