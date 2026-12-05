/*
 *  forced_positioning.cpp - Forced positioning after the end of the timed function
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8.h"
#include "out8_scenario.h"
#include "catch.hpp"

// Forced positioning object, 2 bits (p. 300): bit 1 activates the priority, bit 0 is the forced state. When the
// priority ends, the output takes the internal switching state, "dem Schalten-Objektwert entsprechend".

namespace
{
    constexpr unsigned Output = 1;
    constexpr unsigned ForcedObject = 1; //!< additional function 1
    constexpr unsigned PriorityOn = 0b11;
    constexpr unsigned PriorityInactive = 0b00;
    constexpr uint8_t DurationFactor = 4; //!< 4 x 130 ms
    constexpr unsigned DurationMs = DurationFactor * TimeBaseMs;
    constexpr unsigned MarginMs = 10; //!< distance of the check from the end of the duration
} // namespace

TEST_CASE_METHOD(Out8TestFixture, "OUT8 - Forced positioning after the timed function", "[FORCED][TIME]")
{
    // When the timed function has ended, the internal switching state of the output is off. Own reading of p. 300:
    // the switching object holds that state, so the output opens again when a forced positioning ends.
    Out8Scenario device;
    device.start(Out8Parameters()
                         .timedFunction(Output, 0, DurationFactor, OffTelegramReaction::SwitchOff)
                         .additionalFunction(ForcedObject, Output, AdditionalFunction::ForcedPositioning));

    device.receiveSwitching(Output, 1);
    REQUIRE(device.contactClosed(Output));
    device.advanceTime(DurationMs + MarginMs);
    REQUIRE_FALSE(device.contactClosed(Output));

    device.receiveAdditional(ForcedObject, PriorityOn);
    REQUIRE(device.contactClosed(Output));
    device.receiveAdditional(ForcedObject, PriorityInactive);
    REQUIRE_FALSE(device.contactClosed(Output));
}
