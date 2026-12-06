/*
 *  time_function_logic.cpp - The logic object of an output works on the output of its time function
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8.h"
#include "out8_scenario.h"
#include "catch.hpp"

// Function diagram with logic object (p. 296): switching object -> time function -> logic -> relay operation.
// The logic therefore combines the logic object with the output of the time function, not with the switching object.

namespace
{
    constexpr unsigned Output = 1;
    constexpr unsigned LogicObject = 1;   //!< additional function 1
    constexpr uint8_t DelayFactor = 2;    //!< 2 x 130 ms
    constexpr uint8_t DurationFactor = 4; //!< 4 x 130 ms
    constexpr unsigned DelayMs = DelayFactor * TimeBaseMs;
    constexpr unsigned DurationMs = DurationFactor * TimeBaseMs;
    constexpr unsigned MarginMs = 10; //!< distance of the checks from the end of a delay
} // namespace

TEST_CASE_METHOD(Out8TestFixture, "OUT8 - Logic behind the switch-on delay", "[LOGIC][TIME]")
{
    // OR with logic object 0 passes the output of the time function on. During the switch-on delay (p. 298) that
    // output is still off, so the contact closes only when the delay has expired.
    Out8Scenario device;
    device.start(Out8Parameters()
                         .switchOnDelay(Output, DelayFactor)
                         .additionalFunction(LogicObject, Output, AdditionalFunction::Logic, LogicFunction::Or));
    REQUIRE_FALSE(device.contactClosed(Output));

    device.receiveSwitching(Output, 1);
    REQUIRE_FALSE(device.contactClosed(Output));
    device.advanceTime(DelayMs - MarginMs);
    REQUIRE_FALSE(device.contactClosed(Output));
    device.advanceTime(2 * MarginMs);
    REQUIRE(device.contactClosed(Output));
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 - Logic behind the timed function", "[LOGIC][TIME]")
{
    // Timed function without switch-on delay (p. 298): the output of the time function is on for the duration,
    // here the switch-off delay (own reading, see Out8Parameters::timedFunction()).
    // OR with logic object 1 closes the contact; a switching 1 starts the timed function, so the contact stays
    // closed when the logic object returns to 0, until the duration has expired.
    Out8Scenario device;
    device.start(Out8Parameters()
                         .timedFunction(Output, 0, DurationFactor, OffTelegramReaction::SwitchOff)
                         .additionalFunction(LogicObject, Output, AdditionalFunction::Logic, LogicFunction::Or));

    device.receiveAdditional(LogicObject, 1);
    REQUIRE(device.contactClosed(Output));
    device.receiveSwitching(Output, 1);
    REQUIRE(device.contactClosed(Output));
    device.receiveAdditional(LogicObject, 0);
    REQUIRE(device.contactClosed(Output));
    device.advanceTime(DurationMs - MarginMs);
    REQUIRE(device.contactClosed(Output));
    device.advanceTime(2 * MarginMs);
    REQUIRE_FALSE(device.contactClosed(Output));
}
