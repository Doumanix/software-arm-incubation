/*
 *  bus_voltage_failure.cpp - Bus voltage failure and return of the rol-jal-bim112 with BUSFAIL
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "roljal_device.h"
#include "app_main.h"
#include "catch.hpp"
#include <cstdlib>

extern NonVolatileSetting AppNovSetting;

namespace
{
    constexpr unsigned Up1 = 0x01;      //!< relay "up" of channel 1
    constexpr unsigned Down1 = 0x02;    //!< relay "down" of channel 1
    constexpr unsigned FailureMs = 50;  //!< longer than the failure time of the monitor (20 ms)
    constexpr unsigned ReturnMs = 1600; //!< longer than the return time of the monitor (1500 ms)
    constexpr unsigned StartMs = 1000;  //!< longer than the start of the application
    constexpr unsigned MoveMs = 3000;   //!< channel 1 moves down from 0 to about 76 of 255 (10 s for all)
    constexpr int MoveTolerance = 2;    //!< the motor runs on until the failure is qualified

    /** Started, channel 1 moved down for MoveMs, then a qualified failure: the stored position of channel 1. */
    int failAfterMove(RolJalDevice& device)
    {
        device.powerUp(RolJalParameters());
        device.receiveUpDown(1, 1);
        device.runFor(MoveMs);
        REQUIRE(device.relays() == Down1);
        const int moved = device.position(1);
        REQUIRE(moved > 50);

        device.setBusVoltage(false);
        device.runFor(FailureMs);
        REQUIRE(device.probes().stores == 1);
        REQUIRE(device.probes().stops == 1);
        device.clearProbes();
        return moved;
    }
} // namespace

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Cold start reports no return", "[BUSFAIL]")
{
    // The monitor starts UNKNOWN and becomes OK without a return: setup() starts the application once
    RolJalDevice device;
    device.powerUp(RolJalParameters());
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().inits == 1);
    CHECK(device.probes().monitorStarts == 1);
    CHECK(device.probes().stops == 0);
    CHECK(device.relays() == 0);

    device.clearProbes();
    device.runFor(ReturnMs + StartMs);
    CHECK(device.probes().recalls == 0);
    CHECK(device.probes().begins == 0);
    CHECK(device.probes().inits == 0);
    CHECK(device.probes().stops == 0);
    CHECK(device.relays() == 0);
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Failure and return restore the positions", "[BUSFAIL]")
{
    RolJalDevice device;
    const int moved = failAfterMove(device);

    device.setBusVoltage(true);
    device.runFor(ReturnMs + StartMs);
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().inits == 1);
    CHECK(device.probes().stores == 0);
    CHECK(device.probes().stops == 0);
    CHECK(device.relays() == 0);
    CHECK(std::abs(device.position(1) - moved) <= MoveTolerance);
    CHECK(device.position(2) == 0);
    CHECK(bcu.applicationRunning());
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Motor order after the return", "[BUSFAIL]")
{
    RolJalDevice device;
    failAfterMove(device);
    device.setBusVoltage(true);
    device.runFor(ReturnMs + StartMs);
    REQUIRE(device.relays() == 0);

    device.receiveUpDown(1, 0);
    device.runFor(StartMs);
    CHECK(device.relays() == Up1);
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Short dips", "[BUSFAIL]")
{
    // Dips shorter than the failure time (20 ms) are no failure; a dip during the return time (1500 ms) starts the
    // return time again. No start before the return is qualified, then one start.
    RolJalDevice device;
    constexpr unsigned DipMs = 10;
    constexpr unsigned PartOfReturnMs = 1000;

    SECTION("in operation")
    {
        device.powerUp(RolJalParameters());
        device.receiveUpDown(1, 1);
        device.clearProbes();
        device.setBusVoltage(false);
        device.runFor(DipMs);
        device.setBusVoltage(true);
        device.runFor(ReturnMs);
        CHECK(device.probes().stores == 0);
        CHECK(device.probes().stops == 0);
        CHECK(device.probes().recalls == 0);
        CHECK(device.relays() == Down1);
    }
    SECTION("during the return time")
    {
        failAfterMove(device);
        device.setBusVoltage(true);
        device.runFor(PartOfReturnMs);
        device.setBusVoltage(false);
        device.runFor(DipMs);
        device.setBusVoltage(true);
        device.runFor(PartOfReturnMs);
        CHECK(device.probes().recalls == 0);
        CHECK(device.probes().inits == 0);

        device.runFor(ReturnMs - PartOfReturnMs + StartMs);
        CHECK(device.probes().recalls == 1);
        CHECK(device.probes().begins == 1);
        CHECK(device.probes().inits == 1);
    }
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Damaged stored positions", "[BUSFAIL]")
{
    // The check sum of the stored positions does not fit: the start takes the default (all 0) and starts once
    RolJalDevice device;
    failAfterMove(device);
    uint8_t* stored = AppNovSetting.GetMemMapper()->memoryPtr(0, false);
    REQUIRE(stored != nullptr);
    stored[sizeof(ApplicationData)] ^= 0xFF; // the check sum behind the data

    device.setBusVoltage(true);
    device.runFor(ReturnMs + StartMs + StartMs); // Debug shows the damage with the info LED for 1 s
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().inits == 1);
    CHECK(device.position(1) == 0);
    CHECK(bcu.applicationRunning());
}
