/*
 *  catalog_lock.cpp - Scenario catalogue in16, group SP (lock), sets A, C, D, E and F
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16_device.h"
#include "catch.hpp"

// Source H: MDT technical manual binary inputs BE, 7/2013 (MDT_THB_Binaereingang_01.pdf), pages as given per scenario.
// Source P: ETS product database MDT_KP_BE_01_Binary_Input_V20a.knxprod, application M-0083_A-0030-20.
// Object 5c + 4 locks channel c, a grouped pair uses the lock object of its first channel (catalogue 3.1). Decisions:
// F13 (0 ends the lock, no telegram at its begin or end), F14 (nothing during the lock; afterwards the cycle in the
// old timing with the current state, no telegram at once; no change is sent later; a running delay ends), F15 (dimming
// and moving end without a stop, a locked counter does not count), F16 (the logic sees a locked input).
// Sets as in catalogue 3.2: A switching, C dimming, D blind, E counter, F logic.

SCENARIO("SP-01 a locked channel sends nothing", "[in16][katalog][sp]")
{
    // Source: H p. 17; catalogue 4.13 SP-01
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("object 4 = 1 arrives, then A rises and falls")
        {
            dev.receiveObject(4, 1);
            dev.press('A', CatalogShortHoldMs);
            dev.runFor(100);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

SCENARIO("SP-02 object 4 = 0 ends the lock", "[in16][katalog][sp]")
{
    // Source: H p. 17 (only "1 sperrt"), decision F13; catalogue 4.13 SP-02, after SP-01
    GIVEN("set A after SP-01")
    {
        In16Device dev('A');
        dev.receiveObject(4, 1);
        dev.press('A', CatalogShortHoldMs);
        dev.runFor(100);
        REQUIRE(dev.sentCount() == 0);

        WHEN("object 4 = 0 arrives, then A rises")
        {
            dev.receiveObject(4, 0);
            dev.setInput('A', true);

            THEN("object 0 is 1")
            {
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("SP-03 the begin and the end of the lock send nothing", "[in16][katalog][sp]")
{
    // Source: P (no reaction to the lock), decision F13; catalogue 4.13 SP-03
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("object 4 = 1, then object 4 = 0 arrives")
        {
            dev.receiveObject(4, 1);
            dev.runFor(100);
            dev.receiveObject(4, 0);
            dev.runFor(100);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

SCENARIO("SP-04 a repeated lock telegram keeps the lock until object 4 = 0", "[in16][katalog][sp]")
{
    // Source: H p. 17; catalogue 4.13 SP-04
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("object 4 = 1 twice, A rises; object 4 = 0, A falls and rises")
        {
            dev.receiveObject(4, 1);
            dev.receiveObject(4, 1);
            dev.setInput('A', true);
            dev.runFor(100);
            REQUIRE(dev.sentCount() == 0);
            dev.receiveObject(4, 0);
            dev.setInput('A', false);
            dev.runFor(100);
            dev.setInput('A', true);

            THEN("locked until the 0, then object 0 is 1")
            {
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("SP-05 a repeated object 4 = 0 leaves the channel free", "[in16][katalog][sp]")
{
    // Source: H p. 17; catalogue 4.13 SP-05
    GIVEN("set A, not locked")
    {
        In16Device dev('A');

        WHEN("object 4 = 0 twice, then A rises")
        {
            dev.receiveObject(4, 0);
            dev.receiveObject(4, 0);
            dev.setInput('A', true);

            THEN("object 0 is 1")
            {
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("SP-06 after the lock the cycle goes on in its old timing", "[in16][katalog][sp]")
{
    // Source: decision F14 (during the lock nothing, afterwards the cycle in the old timing with the current state, no
    // telegram at once); catalogue 4.13 SP-06
    GIVEN("set A, F = 1 since the start and its cycle runs")
    {
        In16Device dev('A');
        dev.setInput('F', true);
        dev.runUntil(12000 - 1);
        REQUIRE(dev.sentOn(25) == std::vector<unsigned>{0, 0});
        dev.clearSent();

        WHEN("object 29 = 1 arrives at 12 s, 30 s later object 29 = 0, then 30 s pass")
        {
            dev.runUntil(12000);
            dev.receiveObject(29, 1);
            dev.runUntil(42000);
            const std::vector<unsigned> duringLock = dev.sentOn(25);
            dev.receiveObject(29, 0);
            dev.runUntil(72000);

            THEN("nothing during the lock, then object 25 is 0 at 50, 60 and 70 s")
            {
                REQUIRE(duringLock == std::vector<unsigned>{});
                REQUIRE(dev.sentOn(25) == std::vector<unsigned>{0, 0, 0});
                const std::vector<unsigned> times = dev.sentTimesOn(25);
                CAPTURE(times);
                REQUIRE(withinCatalogTolerance(times[0], 5 * CatalogCycleMs));
                REQUIRE(withinCatalogTolerance(times[1], 6 * CatalogCycleMs));
                REQUIRE(withinCatalogTolerance(times[2], 7 * CatalogCycleMs));
            }
        }
    }
}

SCENARIO("SP-07 a change during the lock is not sent afterwards", "[in16][katalog][sp]")
{
    // Source: decision F14 (no change is sent later); catalogue 4.13 SP-07
    GIVEN("set A, E = 0")
    {
        In16Device dev('A');

        WHEN("object 24 = 1, E rises, object 24 = 0")
        {
            dev.receiveObject(24, 1);
            dev.setInput('E', true);
            dev.runFor(100);
            dev.receiveObject(24, 0);
            dev.runFor(1000);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentOn(20) == std::vector<unsigned>{});
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

SCENARIO("SP-08 the lock ends a running switch-on delay", "[in16][katalog][sp]")
{
    // Source: decision F14 (a running delay ends); catalogue 4.13 SP-08
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("G rises, object 34 = 1 at 2 s, object 34 = 0 at 3 s, then 10 s pass")
        {
            dev.setInput('G', true);
            dev.resetClock();
            dev.runUntil(2000);
            dev.receiveObject(34, 1);
            dev.runUntil(3000);
            dev.receiveObject(34, 0);
            dev.runFor(10000);

            THEN("object 30 is never 1")
            {
                // F sends its cycle on object 25 meanwhile (Z-06)
                REQUIRE(dev.sentOn(30) == std::vector<unsigned>{});
            }
        }
    }
}

SCENARIO("SP-09 the lock object of a pair locks both channels", "[in16][katalog][sp]")
{
    // Source: H p. 17 ("für das Kanalpaar"); catalogue 4.13 SP-09
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("object 74 = 1 arrives, then O rises and P rises")
        {
            dev.receiveObject(74, 1);
            dev.setInput('O', true);
            dev.runFor(100);
            dev.setInput('P', true);

            THEN("no telegram on object 70")
            {
                REQUIRE(dev.sentOn(70) == std::vector<unsigned>{});
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

SCENARIO("SP-10 the lock ends dimming without a stop", "[in16][katalog][sp]")
{
    // Source: decision F15 (end without a stop); catalogue 4.13 SP-10
    GIVEN("set C, A pressed for 1.5 s (object 1 = 0x09 sent)")
    {
        In16Device dev('C');
        dev.setInput('A', true);
        dev.runFor(1500);
        REQUIRE(dev.sentOn(1) == std::vector<unsigned>{0x09});
        dev.clearSent();

        WHEN("object 4 = 1 arrives, then A is released")
        {
            dev.receiveObject(4, 1);
            dev.setInput('A', false);
            dev.runFor(1000);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

SCENARIO("SP-11 after a lock during dimming a short press switches without a stop",
         "[in16][katalog][sp]")
{
    // Source: H p. 18; catalogue 4.13 SP-11, after SP-10
    GIVEN("set C after SP-10")
    {
        In16Device dev('C');
        dev.setInput('A', true);
        dev.runFor(1500);
        REQUIRE(dev.sentOn(1) == std::vector<unsigned>{0x09});
        dev.receiveObject(4, 1);
        dev.setInput('A', false);
        dev.runFor(1000);
        dev.clearSent();

        WHEN("object 4 = 0 arrives, then A is pressed short")
        {
            dev.receiveObject(4, 0);
            dev.press('A', CatalogShortHoldMs);

            THEN("object 0 is 1, no stop telegram")
            {
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(1) == std::vector<unsigned>{});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("SP-12 a locked one-button blind sends nothing", "[in16][katalog][sp]")
{
    // Source: H p. 17; catalogue 4.13 SP-12
    GIVEN("set D, object 24 = 1")
    {
        In16Device dev('D');
        dev.receiveObject(24, 1);

        WHEN("E is pressed long")
        {
            dev.press('E', CatalogLongHoldMs);
            dev.runFor(300);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

SCENARIO("SP-13 a locked counter does not count", "[in16][katalog][sp]")
{
    // Source: decision F15 (the counter does not count); catalogue 4.13 SP-13
    GIVEN("set E, object 4 = 1")
    {
        In16Device dev('E');
        dev.receiveObject(4, 1);

        WHEN("A is operated 5 times, object 4 = 0, A is operated 5 times")
        {
            for (int i = 0; i < 5; i++)
            {
                dev.press('A', 100);
                dev.runFor(100);
            }
            const size_t duringLock = dev.sentCount();
            dev.receiveObject(4, 0);
            for (int i = 0; i < 5; i++)
            {
                dev.press('A', 100);
                dev.runFor(100);
            }

            THEN("nothing during the lock, then object 3 is 5")
            {
                REQUIRE(duringLock == 0);
                REQUIRE(dev.sentDataOn(3) == std::vector<std::vector<uint8_t>>{counterData(5)});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("SP-14 the logic sees a locked input", "[in16][katalog][sp]")
{
    // Source: decision F16 (the logic sees the input also when it is locked); catalogue 4.13 SP-14
    GIVEN("set F, object 4 = 1, B = 1, object 80 = 1")
    {
        In16Device dev('F');
        dev.receiveObject(4, 1);
        dev.setInput('B', true);
        dev.receiveObject(80, 1);
        dev.clearSent();

        WHEN("A = 1")
        {
            dev.setInput('A', true);

            THEN("object 82 is 1, object 0 nothing")
            {
                REQUIRE(dev.sentOn(82) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("SP-15 after the lock the cycle sends the input state changed during the lock", "[in16][katalog][sp]")
{
    // Source: decision F14 (afterwards the cycle in the old timing with the current state, no telegram at once);
    // catalogue 4.13 SP-15
    GIVEN("set A, F = 1 since the start and its cycle runs")
    {
        In16Device dev('A');
        dev.setInput('F', true);
        dev.runUntil(12000 - 1);
        REQUIRE(dev.sentOn(25) == std::vector<unsigned>{0, 0});
        dev.clearSent();

        WHEN("object 29 = 1 at 12 s, F falls at 15 s, object 29 = 0 at 22 s, the time runs until 40 s")
        {
            dev.runUntil(12000);
            dev.receiveObject(29, 1);
            dev.edgeAt('F', false, 15000);
            dev.runUntil(22000);
            dev.receiveObject(29, 0);
            dev.runUntil(4 * CatalogCycleMs + 4 * CatalogCycleMs * CatalogTolerancePercent / 100);

            THEN("nothing during the lock and at its end, then object 25 is 1 at 30 and 40 s")
            {
                REQUIRE(dev.sentOn(25) == std::vector<unsigned>{1, 1});
                const std::vector<unsigned> times = dev.sentTimesOn(25);
                CAPTURE(times);
                REQUIRE(withinCatalogTolerance(times[0], 3 * CatalogCycleMs));
                REQUIRE(withinCatalogTolerance(times[1], 4 * CatalogCycleMs));
            }
        }
    }
}
