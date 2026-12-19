/*
 *  catalog_switch_lock.cpp - Scenario catalogue in8, group SP (lock of switching inputs), set E
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in8_device.h"
#include "catch.hpp"

// Source D: Jung technical documentation en_2114reg_2118reg_2126reg_td.pdf, pages as given per scenario.
// Source V: ETS product database ets2.vd_ of the Jung 2118, parameter IDs as given per scenario.
// Set E: input 1 locked = 1, begin ON, end OFF, cyclic; input 2 locked = 0, begin TOGGLE, end current state;
// input 3 locked = 1 without begin and end, cyclic every 1.04 s * 3; input 4 lock function off. All inputs x.1 rising
// ON / falling OFF, x.2 the other way round (P2 = 96). The lock objects receive their values from the bus.

namespace
{
    constexpr unsigned CycleInput1And3 = catalogTime(3, 3); //!< 0x1F6 = 30, 0x1F7 = 30, factor 3

    /** Telegrams of input n on x.1 and x.2. Inputs 1 and 3 of set E also send cyclically, so "no telegram" of a
     *  scenario means none of the input it is about. */
    size_t inputTelegrams(const In8Device& dev, unsigned input)
    {
        return dev.sentOn(primaryObject(input)).size() + dev.sentOn(secondaryObject(input)).size();
    }
} // namespace

SCENARIO("SP-01 lock begin sends ON on both objects", "[in8][katalog][sp]")
{
    // Source: D p. 115, V 162255; catalogue 4.6 SP-01
    GIVEN("set E and object 0 is 0")
    {
        In8Device dev(In8Config::setE());

        WHEN("object 16 receives 1")
        {
            dev.receiveObject(lockObject(1), 1);

            THEN("object 0 is 1 and object 8 is 1")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(secondaryObject(1)) == std::vector<unsigned>{1});
            }
        }
    }
}

SCENARIO("SP-02 a locked input ignores its edges", "[in8][katalog][sp]")
{
    // Source: D p. 115 ("edges ... not accepted"); catalogue 4.6 SP-02
    GIVEN("set E after SP-01")
    {
        In8Device dev(In8Config::setE());
        dev.receiveObject(lockObject(1), 1);
        dev.clearSent();

        WHEN("input 1 rises and falls")
        {
            dev.setInput(1, true);
            dev.runFor(100);
            dev.setInput(1, false);
            dev.runFor(100);

            THEN("no telegram is sent")
            {
                REQUIRE(inputTelegrams(dev, 1) == 0);
            }
        }
    }
}

SCENARIO("SP-03 lock end sends OFF on both objects", "[in8][katalog][sp]")
{
    // Source: D p. 115, V 162251; catalogue 4.6 SP-03
    GIVEN("set E after SP-02")
    {
        In8Device dev(In8Config::setE());
        dev.receiveObject(lockObject(1), 1);
        dev.setInput(1, true);
        dev.runFor(100);
        dev.setInput(1, false);
        dev.runFor(100);
        dev.clearSent();

        WHEN("object 16 receives 0")
        {
            dev.receiveObject(lockObject(1), 0);

            THEN("object 0 is 0 and object 8 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == std::vector<unsigned>{0});
                REQUIRE(dev.sentOn(secondaryObject(1)) == std::vector<unsigned>{0});
            }
        }
    }
}

SCENARIO("SP-04 every lock telegram 1 sends the begin action", "[in8][katalog][sp][.][in8-abweichung]")
{
    // Source: D p. 115 ("each time"); catalogue 4.6 SP-04
    // Deviation of the product: objectUpdated() reacts only when the value of the lock object changes
    // (app_in8.cpp:100); the second 1 sends nothing.
    GIVEN("set E")
    {
        In8Device dev(In8Config::setE());

        WHEN("object 16 receives 1 and once more 1")
        {
            dev.receiveObject(lockObject(1), 1);
            dev.receiveObject(lockObject(1), 1);

            THEN("both times object 0 is 1 and object 8 is 1")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == (std::vector<unsigned>{1, 1}));
                REQUIRE(dev.sentOn(secondaryObject(1)) == (std::vector<unsigned>{1, 1}));
            }
        }
    }
}

SCENARIO("SP-05 every lock telegram 0 sends the end action", "[in8][katalog][sp][.][in8-abweichung]")
{
    // Source: D p. 115; catalogue 4.6 SP-05
    // Deviation of the product: objectUpdated() reacts only when the value of the lock object changes
    // (app_in8.cpp:100); the second 0 sends nothing.
    GIVEN("set E after SP-04")
    {
        In8Device dev(In8Config::setE());
        dev.receiveObject(lockObject(1), 1);
        dev.receiveObject(lockObject(1), 1);
        dev.clearSent();

        WHEN("object 16 receives 0 and once more 0")
        {
            dev.receiveObject(lockObject(1), 0);
            dev.receiveObject(lockObject(1), 0);

            THEN("both times object 0 is 0 and object 8 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == (std::vector<unsigned>{0, 0}));
                REQUIRE(dev.sentOn(secondaryObject(1)) == (std::vector<unsigned>{0, 0}));
            }
        }
    }
}

SCENARIO("SP-06 lock begin with lock = 0 toggles both objects", "[in8][katalog][sp]")
{
    // Source: D p. 115, V 162254; catalogue 4.6 SP-06
    GIVEN("set E, object 1 is 0 and object 9 is 0")
    {
        In8Device dev(In8Config::setE());

        WHEN("object 17 receives 0")
        {
            dev.receiveObject(lockObject(2), 0);

            THEN("object 1 is 1 and object 9 is 1")
            {
                REQUIRE(dev.sentOn(primaryObject(2)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(secondaryObject(2)) == std::vector<unsigned>{1});
            }
        }
    }
}

SCENARIO("SP-07 an input locked with lock = 0 ignores its edges", "[in8][katalog][sp][.][in8-abweichung]")
{
    // Source: D p. 115; catalogue 4.6 SP-07
    // Deviation of the product: inputChanged() checks the raw value of the lock object (app_in8.cpp:50); with lock = 0
    // the locked input is taken as free and sends object 1 = 1, object 9 = 0.
    GIVEN("set E after SP-06 (input 2 locked)")
    {
        In8Device dev(In8Config::setE());
        dev.receiveObject(lockObject(2), 0);
        dev.clearSent();

        WHEN("input 2 rises")
        {
            dev.setInput(2, true);
            dev.runFor(100);

            THEN("no telegram is sent")
            {
                REQUIRE(inputTelegrams(dev, 2) == 0);
            }
        }
    }
}

SCENARIO("SP-08 lock end sends the commands of the current edge", "[in8][katalog][sp]")
{
    // Source: V 162251, decision F2 (command of the matching edge per object); catalogue 4.6 SP-08.
    // Input 2 is 1: x.1 rising edge ON, x.2 rising edge OFF.
    GIVEN("set E after SP-07, input 2 is 1")
    {
        In8Device dev(In8Config::setE());
        dev.receiveObject(lockObject(2), 0);
        dev.setInput(2, true);
        dev.runFor(100);
        dev.clearSent();

        WHEN("object 17 receives 1")
        {
            dev.receiveObject(lockObject(2), 1);

            THEN("object 1 is 1 and object 9 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(2)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(secondaryObject(2)) == std::vector<unsigned>{0});
            }
        }
    }
}

SCENARIO("SP-09 an input with lock = 0 is free while its lock object is 1", "[in8][katalog][sp][.][in8-abweichung]")
{
    // Source: D p. 115, V 162254; catalogue 4.6 SP-09
    // Deviation of the product: inputChanged() checks the raw value of the lock object (app_in8.cpp:50); with lock = 0
    // the free input is taken as locked and sends nothing.
    GIVEN("set E and object 17 is 1 (free)")
    {
        In8Device dev(In8Config::setE());
        dev.receiveObject(lockObject(2), 1);
        dev.clearSent();

        WHEN("input 2 rises")
        {
            dev.setInput(2, true);

            THEN("object 1 is 1 and object 9 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(2)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(secondaryObject(2)) == std::vector<unsigned>{0});
            }
        }
    }
}

SCENARIO("SP-10 a locked input sends no cyclic telegrams", "[in8][katalog][sp]")
{
    // Source: D p. 115; catalogue 4.6 SP-10
    GIVEN("set E, input 3 is 1 and the cycle runs")
    {
        In8Device dev(In8Config::setE());
        dev.setInput(3, true);
        dev.runFor(CycleInput1And3 + 500);
        REQUIRE(dev.sentOn(primaryObject(3)).size() == 2);
        dev.clearSent();

        WHEN("object 18 receives 1 and 10 s pass")
        {
            dev.receiveObject(lockObject(3), 1);
            dev.runFor(10000);

            THEN("no telegram is sent")
            {
                REQUIRE(inputTelegrams(dev, 3) == 0);
            }
        }
    }
}

SCENARIO("SP-11 after a lock without end action the input sends only after its next edge",
         "[in8][katalog][sp][.][in8-abweichung]")
{
    // Source: D p. 115 ("no telegram", then only after an update); catalogue 4.6 SP-11
    // Deviation of the product: handlePeriodic() skips the locked input (app_in8.cpp:114), its cycle timer runs out,
    // and after the lock switchPeriodic() sends again at once and then cyclically (switch.cpp:106) without an edge.
    GIVEN("set E after SP-10")
    {
        In8Device dev(In8Config::setE());
        dev.setInput(3, true);
        dev.runFor(CycleInput1And3 + 500);
        dev.receiveObject(lockObject(3), 1);
        dev.runFor(10000);
        dev.clearSent();

        WHEN("object 18 receives 0, 10 s pass and input 3 falls")
        {
            dev.receiveObject(lockObject(3), 0);
            dev.runFor(10000);
            const size_t beforeEdge = inputTelegrams(dev, 3);
            dev.setInput(3, false);
            dev.resetClock();
            dev.runFor(10000);

            THEN("no telegram until the edge, then object 2 is 0 and the cycle runs every 3.12 s again")
            {
                REQUIRE(beforeEdge == 0);
                const std::vector<unsigned> values = dev.sentOn(primaryObject(3));
                const std::vector<unsigned> times = dev.sentTimesOn(primaryObject(3));
                REQUIRE(values.size() >= 3);
                REQUIRE(times[0] == 0);
                for (size_t k = 0; k < values.size(); k++)
                {
                    REQUIRE(values[k] == 0);
                }
                for (size_t k = 2; k < times.size(); k++)
                {
                    CAPTURE(k, times[k - 1], times[k]);
                    REQUIRE(withinCatalogTolerance(times[k] - times[k - 1], CycleInput1And3));
                }
            }
        }
    }
}

SCENARIO("SP-12 lock end sends at once and the cycle repeats the object value", "[in8][katalog][sp]")
{
    // Source: D p. 115 ("in any other cases"); catalogue 4.6 SP-12
    GIVEN("set E, input 1 is 1, the cycle runs and object 16 is 1")
    {
        In8Device dev(In8Config::setE());
        dev.setInput(1, true);
        dev.runFor(100);
        dev.receiveObject(lockObject(1), 1);
        dev.clearSent();
        const unsigned sincePowerUp = dev.clock(); // the clock of In8Device starts at the end of the power-up
        dev.resetClock();

        WHEN("object 16 receives 0 and 7 s pass")
        {
            dev.receiveObject(lockObject(1), 0);
            dev.runUntil(7000);

            THEN("object 0 is 0 and object 8 is 0 at once, then object 0 repeats 0 in the cycle")
            {
                // The cycle runs on its raster from the power-up (F3): repetition k comes k * 3.12 s after the power-up
                const std::vector<unsigned> values = dev.sentOn(primaryObject(1));
                const std::vector<unsigned> times = dev.sentTimesOn(primaryObject(1));
                REQUIRE(values.size() >= 3);
                REQUIRE(times[0] == 0);
                REQUIRE(times[1] > 0);
                for (size_t k = 0; k < values.size(); k++)
                {
                    REQUIRE(values[k] == 0);
                }
                for (size_t k = 1; k < times.size(); k++)
                {
                    const unsigned nominal = static_cast<unsigned>(k) * CycleInput1And3;
                    CAPTURE(k, sincePowerUp, times[k]);
                    REQUIRE(withinCatalogTolerance(sincePowerUp + times[k], nominal));
                }
                REQUIRE(dev.sentOn(secondaryObject(1))[0] == 0);
                REQUIRE(dev.sentTimesOn(secondaryObject(1))[0] == 0);
            }
        }
    }
}

SCENARIO("SP-13 with the lock function off the lock object has no effect", "[in8][katalog][sp][.][in8-abweichung]")
{
    // Source: V 161674 ("Sperrfunktion gesperrt"), D p. 112; catalogue 4.6 SP-13
    // Deviation of the product: inputChanged() checks the raw value of the lock object also with the lock function off
    // (app_in8.cpp:50); input 4 sends nothing.
    GIVEN("set E")
    {
        In8Device dev(In8Config::setE());

        WHEN("object 19 receives 1 and input 4 rises")
        {
            dev.receiveObject(lockObject(4), 1);
            dev.setInput(4, true);

            THEN("no telegram on the lock object, object 3 is 1 and object 11 is 0")
            {
                REQUIRE(dev.sentOn(lockObject(4)).empty());
                REQUIRE(dev.sentOn(primaryObject(4)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(secondaryObject(4)) == std::vector<unsigned>{0});
            }
        }
    }
}

SCENARIO("SP-14 an input with lock = 0 is free after the power-up until its lock object receives a telegram",
         "[in8][katalog][sp]")
{
    // Source: decision F8 (free until the first telegram on the lock object); catalogue 4.6 SP-14
    GIVEN("set E (input 2 locked = 0) after the power-up")
    {
        In8Device dev(In8Config::setE());

        WHEN("input 2 rises")
        {
            dev.setInput(2, true);

            THEN("object 1 is 1 and object 9 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(2)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(secondaryObject(2)) == std::vector<unsigned>{0});
            }
        }
    }
}
