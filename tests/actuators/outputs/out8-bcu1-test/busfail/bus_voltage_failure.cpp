/*
 *  bus_voltage_failure.cpp - Bus voltage failure and return of the out8 with BUSFAIL
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8.h"
#include "busfail_device.h"
#include "catch.hpp"

namespace
{
    constexpr unsigned Output1 = 0x01;
    constexpr unsigned FailureMs = 50;   //!< longer than the failure time of the monitor (20 ms)
    constexpr unsigned ReturnMs = 1600;  //!< longer than the return time of the monitor (1500 ms)
    constexpr unsigned StartMs = 1000;   //!< longer than the delayed start of the application (Debug: 500 ms)
} // namespace

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - Cold start reports no return", "[BUSFAIL]")
{
    // The monitor starts UNKNOWN and becomes OK without a return: setup() starts the application once, and it
    // starts the monitor once, a second start would forget a failure or return the monitor is qualifying
    BusFailDevice device;
    device.powerUp(Out8Parameters());
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().relayReleases == 1);
    CHECK(device.probes().monitorStarts == 1);
    CHECK(device.probes().stops == 0);

    device.clearProbes();
    device.runFor(ReturnMs + StartMs);

    CHECK(device.probes().recalls == 0);
    CHECK(device.probes().begins == 0);
    CHECK(device.probes().relayReleases == 0);
    CHECK(device.probes().stops == 0);
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - Failure and return restore the relays", "[BUSFAIL]")
{
    BusFailDevice device;
    device.powerUp(Out8Parameters());
    device.receiveSwitching(1, 1);
    device.clearProbes();
    REQUIRE(device.contacts() == Output1);

    device.setBusVoltage(false);
    device.runFor(FailureMs);
    CHECK(device.contacts() == 0);
    CHECK(device.probes().stores == 1);
    CHECK(device.probes().stops == 1);

    device.setBusVoltage(true);
    device.runFor(ReturnMs + StartMs);
    CHECK(device.contacts() == Output1);
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().relayReleases == 1);
    CHECK(device.probes().stops == 1);
}
