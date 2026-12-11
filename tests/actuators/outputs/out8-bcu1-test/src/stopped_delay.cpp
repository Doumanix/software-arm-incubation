/*
 *  stopped_delay.cpp - A delay that is still running at the end of a case does not outlive it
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
    constexpr uint8_t DelayFactor = 2; //!< 2 x 130 ms
    constexpr unsigned DelayMs = DelayFactor * TimeBaseMs;
    constexpr unsigned MarginMs = 10; //!< distance of the check from the end of the delay
} // namespace

TEST_CASE_METHOD(Out8TestFixture, "OUT8 - A running delay ends with the case", "[TIME]")
{
    // The delay of a channel is a deadline in system time. HostTestFixture sets the system time back to 0 for the
    // next case, so a delay still running at the end of a case would expire in the next one, in a channel that has no
    // delay there, and switch it. The fixture stops the application, its delays included, as the device does on a bus
    // voltage failure. This case ends in that way and starts the next case itself, so it does not depend on the order
    // of the cases.
    {
        Out8Scenario device;
        device.start(Out8Parameters().switchOnDelay(Output, DelayFactor));
        device.receiveSwitching(Output, 1);
        REQUIRE_FALSE(device.contactClosed(Output)); // the switch-on delay runs, the case ends with it
    }

    Out8TestFixture nextCase;
    Out8Scenario device;
    device.start(Out8Parameters()); // the same output without a delay, nothing switches it
    device.advanceTime(DelayMs + MarginMs);
    REQUIRE_FALSE(device.contactClosed(Output));
}
