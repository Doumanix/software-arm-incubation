/*
 *  catalog_startup.cpp - Scenario catalogue out8, group A (start-up and bus voltage), parameter set D
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8_device.h"
#include "catch.hpp"

// Source D: Jung 2138.10 REG technical documentation (de_2138.10reg_td.pdf), catalogue pages as given per scenario.
// Set D: after bus voltage return output 1 opens, output 2 closes, output 3 takes the value before the failure.
// The return is reproduced as a restart of the application with the kept relay state
// (Out8Device::restartAfterPowerLoss()).
// The failure itself (A-07 to A-09) is only meaningful at the test bench.

SCENARIO("A-01 output 1 is open after the bus voltage returns", "[out8][katalog][A]")
{
    // Source: D p. 298 (behaviour after bus voltage return: open)
    // Without BUSFAIL the host build opens every channel, so this statement only holds together with A-03.
    GIVEN("set D and output 1 is on")
    {
        Out8Device dev(Out8Config::setD());
        dev.receiveSwitching(1, 1);
        REQUIRE(dev.contactClosed(1));

        WHEN("the bus voltage fails and returns")
        {
            dev.restartAfterPowerLoss();

            THEN("the contact of output 1 is open")
            {
                REQUIRE_FALSE(dev.contactClosed(1));
            }
        }
    }
}

SCENARIO("A-02 output 2 is closed after the bus voltage returns", "[out8][katalog][A]")
{
    // Source: D p. 298 (behaviour after bus voltage return: close)
    GIVEN("set D and output 2 is switched off")
    {
        // Set D closes output 2 at power-up as well, so the contact is opened by switching OFF first.
        Out8Device dev(Out8Config::setD());
        dev.receiveSwitching(2, 0);
        REQUIRE_FALSE(dev.contactClosed(2));

        WHEN("the bus voltage fails and returns")
        {
            dev.restartAfterPowerLoss();

            THEN("the contact of output 2 is closed")
            {
                REQUIRE(dev.contactClosed(2));
            }
        }
    }
}

SCENARIO("A-03 output 3 is on after the bus voltage returns when it was on before",
         "[out8][katalog][A][.][out8-abweichung]")
{
    // Source: D p. 298 (behaviour after bus voltage return: value before the failure)
    // Deviation of the product: initApplication() uses the kept relay state only in builds with BUSFAIL, the host
    // build has none, so the output opens.
    GIVEN("set D and output 3 is on")
    {
        Out8Device dev(Out8Config::setD());
        dev.receiveSwitching(3, 1);
        REQUIRE(dev.contactClosed(3));

        WHEN("the bus voltage fails and returns")
        {
            dev.restartAfterPowerLoss();

            THEN("output 3 is on")
            {
                REQUIRE(dev.contactClosed(3));
            }
        }
    }
}

SCENARIO("A-04 output 3 is off after the bus voltage returns when it was off before", "[out8][katalog][A]")
{
    // Source: D p. 298 (behaviour after bus voltage return: value before the failure)
    // Without BUSFAIL the host build opens every channel, so this statement only holds together with A-03.
    GIVEN("set D and output 3 was switched on and then off")
    {
        Out8Device dev(Out8Config::setD());
        dev.receiveSwitching(3, 1);
        REQUIRE(dev.contactClosed(3));
        dev.receiveSwitching(3, 0);
        REQUIRE_FALSE(dev.contactClosed(3));

        WHEN("the bus voltage fails and returns")
        {
            dev.restartAfterPowerLoss();

            THEN("output 3 is off")
            {
                REQUIRE_FALSE(dev.contactClosed(3));
            }
        }
    }
}

SCENARIO("A-05 feedback 2 is sent with the new state after the bus voltage returns", "[out8][katalog][A]")
{
    // Source: D p. 300 ("updated"). Like A-01 and A-04 this holds for the host build without BUSFAIL: the state after
    // the return comes from the parameter "close" of output 2, not from a kept relay state.
    GIVEN("set D and output 2 is switched off")
    {
        Out8Device dev(Out8Config::setD());
        dev.receiveSwitching(2, 0);
        REQUIRE_FALSE(dev.contactClosed(2));
        dev.clearSent();

        WHEN("the bus voltage fails and returns")
        {
            dev.restartAfterPowerLossKeepingSent();

            THEN("the contact of output 2 is closed and feedback 2 sends 1")
            {
                REQUIRE(dev.contactClosed(2));
                const std::vector<unsigned> feedback = dev.sentFeedback(2);
                REQUIRE_FALSE(feedback.empty());
                REQUIRE(feedback.back() == 1);
            }
        }
    }
}

SCENARIO("A-06 contact of the opener output 4 is closed after the bus voltage returns", "[out8][katalog][A]")
{
    // Source: D p. 298 (behaviour after bus voltage return: close), decision F7 of 2026-11-13: the contact itself.
    // Host build without BUSFAIL, see A-01.
    GIVEN("set D and opener output 4 is on by switching ON, the contact is open")
    {
        Out8Device dev(Out8Config::setD());
        dev.receiveSwitching(4, 1);
        REQUIRE_FALSE(dev.contactClosed(4));

        WHEN("the bus voltage fails and returns")
        {
            dev.restartAfterPowerLoss();

            THEN("the contact of output 4 is closed")
            {
                REQUIRE(dev.contactClosed(4));
            }
        }
    }
}

SCENARIO("A-10 on delay does not delay the closing after the bus voltage returns", "[out8][katalog][A]")
{
    // Source: interpretation confirmed on 2026-11-13 (no page in D). Host build without BUSFAIL, see A-01.
    GIVEN("set D and output 8 (return: close, on delay 1.3 s) is open")
    {
        Out8Device dev(Out8Config::setD());
        dev.receiveSwitching(8, 0);
        REQUIRE_FALSE(dev.contactClosed(8));

        WHEN("the bus voltage fails and returns")
        {
            dev.restartAfterPowerLoss();

            THEN("the contact of output 8 is closed at once and stays closed")
            {
                REQUIRE(dev.contactClosed(8));
                dev.advanceTime(1300);
                REQUIRE(dev.contactClosed(8));
            }
        }
    }
}

SCENARIO("A-11 lock object is 0 after the bus voltage returns - output 7 is no longer locked", "[out8][katalog][A]")
{
    // Source: decision F5 of 2026-11-13 (value 0 after return). Host build without BUSFAIL, see A-01. The read
    // requests of the application for the additional objects get no answer on the host.
    GIVEN("set C and output 7 is locked and off")
    {
        Out8Device dev(Out8Config::setC());
        dev.receiveAdditional(4, 1);
        REQUIRE_FALSE(dev.on(7));
        dev.receiveSwitching(7, 1);
        REQUIRE_FALSE(dev.on(7));

        WHEN("the bus voltage fails and returns and switching object 7 then receives ON")
        {
            dev.restartAfterPowerLoss();
            dev.receiveSwitching(7, 1);

            THEN("output 7 is on")
            {
                REQUIRE(dev.on(7));
            }
        }
    }
}

SCENARIO("A-12 contact of the opener output 4 is open after the bus voltage returns", "[out8][katalog][A]")
{
    // Source: D p. 298 (behaviour after bus voltage return: open), decision F7 of 2026-11-13: the contact itself,
    // counterpart of A-06 (set D2 of 2026-11-17). Host build without BUSFAIL, see A-01.
    GIVEN("set D2 and opener output 4 is off by switching OFF, the contact is closed")
    {
        Out8Device dev(Out8Config::setD2());
        dev.receiveSwitching(4, 0);
        REQUIRE(dev.contactClosed(4));

        WHEN("the bus voltage fails and returns")
        {
            dev.restartAfterPowerLoss();

            THEN("the contact of output 4 is open")
            {
                REQUIRE_FALSE(dev.contactClosed(4));
            }
        }
    }
}
