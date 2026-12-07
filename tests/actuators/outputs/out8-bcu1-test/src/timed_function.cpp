/*
 *  timed_function.cpp - An OFF telegram during the switch-on delay of the timed function
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8.h"
#include "out8_scenario.h"
#include "catch.hpp"

namespace
{
    constexpr unsigned Output = 1;
    constexpr uint8_t DelayFactor = 2;    //!< 2 x 130 ms
    constexpr uint8_t DurationFactor = 4; //!< 4 x 130 ms
    constexpr unsigned DelayMs = DelayFactor * TimeBaseMs;
    constexpr unsigned DurationMs = DurationFactor * TimeBaseMs;
    constexpr unsigned OffAfterMs = DelayMs / 2; //!< the OFF telegram arrives in the middle of the delay
    constexpr unsigned MarginMs = 10;            //!< distance of the check from the end of the delay
} // namespace

TEST_CASE_METHOD(Out8TestFixture, "OUT8 - Switch-off during the switch-on delay", "[TIME]")
{
    // Timed function with switch-on delay and "Reaktion auf AUS-Telegramm: ausschalten" (p. 299). Own reading of
    // the manual, which only says that the output switches off: an OFF telegram that arrives while the switch-on
    // delay runs also ends that delay, so the contact does not close afterwards.
    Out8Scenario device;
    device.start(Out8Parameters().timedFunction(Output, DelayFactor, DurationFactor, OffTelegramReaction::SwitchOff));

    device.receiveSwitching(Output, 1);
    device.advanceTime(OffAfterMs);
    REQUIRE_FALSE(device.contactClosed(Output));
    device.receiveSwitching(Output, 0);
    REQUIRE_FALSE(device.contactClosed(Output));
    // Right after the end of the delay, so the check does not depend on how long the contact would stay closed
    device.advanceTime(DelayMs - OffAfterMs + MarginMs);
    REQUIRE_FALSE(device.contactClosed(Output));
    device.advanceTime(DurationMs);
    REQUIRE_FALSE(device.contactClosed(Output));
}
