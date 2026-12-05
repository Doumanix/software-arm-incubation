/*
 *  switch_on_delay.cpp - An expired switch-on delay does not start again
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
    constexpr unsigned MarginMs = 10;   //!< distance of the check from the end of the delay
    constexpr unsigned QuietDelays = 4; //!< observed delay periods after the switch-on
} // namespace

TEST_CASE_METHOD(Out8TestFixture, "OUT8 - Switch-on delay runs once", "[TIME]")
{
    // The switch-on delay delays an ON telegram by base x factor (p. 298). Own reading: when it has expired, the
    // output is on and stays so without a further telegram; the delay does not start again by itself. With the
    // transmit flag of the switching object a delay that started again would send the switching object again.
    Out8Scenario device;
    device.start(Out8Parameters().switchOnDelay(Output, DelayFactor).switchingObjectTransmits(Output));

    device.receiveSwitching(Output, 1);
    device.advanceTime(DelayMs + MarginMs);
    REQUIRE(device.contactClosed(Output));

    device.clearSent();
    for (unsigned period = 0; period < QuietDelays; period++)
    {
        device.advanceTime(DelayMs);
    }
    REQUIRE(device.contactClosed(Output));
    REQUIRE(device.sentCount() == 0);
}
