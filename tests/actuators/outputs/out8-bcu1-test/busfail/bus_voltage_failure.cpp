/*
 *  bus_voltage_failure.cpp - Bus voltage failure and return of the out8 with BUSFAIL
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8.h"
#include "app_out8.h"
#include "busfail_device.h"
#include "catch.hpp"
#include "app_main.h"

extern NonVolatileSetting AppNovSetting;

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

namespace
{
    /** Started with output 1 on, then a qualified failure: the stored relay state is output 1. */
    void failWithOutput1(BusFailDevice& device)
    {
        device.powerUp(Out8Parameters());
        device.receiveSwitching(1, 1);
        REQUIRE(device.contacts() == Output1);
        device.setBusVoltage(false);
        device.runFor(FailureMs);
        REQUIRE(device.contacts() == 0);
        REQUIRE(device.probes().stores == 1);
        device.clearProbes();
    }
} // namespace

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - The ADC interrupt only reports the return", "[BUSFAIL]")
{
    // The ADC interrupt only reports the return, the first pass of the main loop starts the application once:
    // recall, bcu.begin(), relays. Through loop_noapp() (the BCU is stopped) and through loop() alike.
    BusFailDevice device;
    failWithOutput1(device);

    device.qualifiedReturn();
    CHECK(device.probes().recalls == 0);
    CHECK(device.probes().begins == 0);
    CHECK(device.probes().relayReleases == 0);
    CHECK(device.contacts() == 0);

    SECTION("loop_noapp()")
    {
        device.passLoopNoApp();
    }
    SECTION("loop()")
    {
        device.passLoop();
    }
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().relayReleases == 1);
    CHECK(device.contacts() == Output1);

    // Further passes of both loops do not start it again
    device.passLoop();
    device.passLoopNoApp();
    device.runFor(StartMs);
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().relayReleases == 1);
    CHECK(device.probes().stops == 0);
    CHECK(device.contacts() == Output1);
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - Failure before the return is taken up", "[BUSFAIL]")
{
    // A failure after the report and before the main loop takes it up voids the report: no start, no second
    // storing of the relay state (the relays are off), no second stop of the BCU. The next return starts once.
    BusFailDevice device;
    failWithOutput1(device);

    device.qualifiedReturn();
    SECTION("before the main loop runs")
    {
        device.qualifiedFailure();
        device.passLoopNoApp();
    }
    SECTION("as the main loop takes it up")
    {
        device.at(StartPoint::Lock, [&device]() { device.qualifiedFailure(); });
        device.passLoopNoApp();
    }
    CHECK(device.probes().recalls == 0);
    CHECK(device.probes().begins == 0);
    CHECK(device.probes().relayReleases == 0);
    CHECK(device.probes().stores == 0);
    CHECK(device.probes().stops == 0);
    CHECK(device.contacts() == 0);

    device.qualifiedReturn();
    device.passLoopNoApp();
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().relayReleases == 1);
    CHECK(device.contacts() == Output1);
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - A falling voltage defers the return", "[BUSFAIL]")
{
    // Reported return, then the voltage falls again, not long enough for a failure (20 ms): the main loop leaves the
    // return for later and takes it up when the voltage fits again
    BusFailDevice device;
    failWithOutput1(device);

    device.qualifiedReturn();
    device.setBusVoltage(false);
    device.sampleNow();
    device.passLoopNoApp();
    device.passLoopNoApp();
    CHECK(device.probes().recalls == 0);
    CHECK(device.probes().relayReleases == 0);

    device.setBusVoltage(true);
    device.runFor(5);
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().relayReleases == 1);
    CHECK(device.contacts() == Output1);
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - Failure during the start", "[BUSFAIL]")
{
    // The main loop has taken up the return and starts the application, then the bus voltage fails again. The ADC
    // interrupt only switches off the outputs: no relay action after that, the stored relay state stays, the BCU is
    // stopped once, by the main loop and not inside bcu.begin(). The next return starts the application once.
    BusFailDevice device;
    failWithOutput1(device);
    device.qualifiedReturn();

    unsigned begins = 1;
    unsigned stops = 1;
    SECTION("while the stored relay state is read")
    {
        device.at(StartPoint::AfterRecall, [&device]() { device.qualifiedFailure(); });
        begins = 0;
        stops = 0;
    }
    SECTION("inside bcu.begin()")
    {
        device.at(StartPoint::InsideBegin, [&device]() { device.qualifiedFailure(); });
    }
    SECTION("during the delayed start")
    {
        device.at(StartPoint::AfterBegin, [&device]() { device.setBusVoltage(false); });
    }
    SECTION("just before the relays are released")
    {
        device.at(StartPoint::AfterBegin, [&device]() {
            device.at(StartPoint::Lock, [&device]() { device.qualifiedFailure(); });
        });
    }
    device.passLoopNoApp();
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == begins);
    CHECK(device.probes().relayReleases == 0);
    CHECK(device.probes().stores == 0);
    CHECK(device.probes().stops == stops);
    CHECK(device.probes().stopsInsideBegin == 0);
    CHECK(device.contacts() == 0);
    CHECK_FALSE(bcu.applicationRunning());

    device.setBusVoltage(true);
    device.runFor(ReturnMs + StartMs);
    CHECK(device.probes().recalls == 2);
    CHECK(device.probes().begins == begins + 1);
    CHECK(device.probes().relayReleases == 1);
    CHECK(device.probes().stores == 0);
    CHECK(device.probes().stops == stops);
    CHECK(device.contacts() == Output1);
    CHECK(bcu.applicationRunning());
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - Failure at the relay release", "[BUSFAIL]")
{
    // The failure comes while the relays are released with interrupts masked: it waits until they are switched, then
    // saves the new relay state and stops as in operation
    BusFailDevice device;
    failWithOutput1(device);
    device.qualifiedReturn();
    device.at(StartPoint::AfterBegin, [&device]() {
        device.at(StartPoint::Masked, [&device]() { device.qualifiedFailure(); });
    });
    device.passLoopNoApp();
    CHECK(device.probes().interruptsHeld == 1);
    CHECK(device.probes().relayReleases == 1);
    CHECK(device.probes().stores == 1);
    CHECK(device.probes().stops == 1);
    CHECK(device.contacts() == 0);

    device.setBusVoltage(true);
    device.runFor(ReturnMs + StartMs);
    CHECK(device.probes().relayReleases == 2);
    CHECK(device.contacts() == Output1);
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - Failure and return during the cold start", "[BUSFAIL]")
{
    // A qualified failure and return while setup() starts the application: setup() ends its start without relays and
    // stops the BCU, the main loop takes up the return and starts the application once
    BusFailDevice device;
    device.at(StartPoint::AfterRecall, [&device]() {
        device.qualifiedFailure();
        device.qualifiedReturn();
    });
    device.powerUp(Out8Parameters().afterBusVoltageReturn(1, BusVoltageReturn::CloseContact));
    CHECK(device.probes().recalls == 2);
    CHECK(device.probes().begins == 2);
    CHECK(device.probes().relayReleases == 1);
    CHECK(device.probes().stops == 1);
    CHECK(device.probes().stores == 0);
    CHECK(device.contacts() == Output1);

    device.clearProbes();
    device.runFor(ReturnMs + StartMs);
    CHECK(device.probes().recalls == 0);
    CHECK(device.probes().relayReleases == 0);
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - Short dips", "[BUSFAIL]")
{
    // Dips shorter than the failure time (20 ms) are no failure; a dip during the return time (1500 ms) starts the
    // return time again. No relay action before the return is qualified, then one start.
    BusFailDevice device;
    constexpr unsigned DipMs = 10;
    constexpr unsigned PartOfReturnMs = 1000;

    SECTION("in operation")
    {
        device.powerUp(Out8Parameters());
        device.receiveSwitching(1, 1);
        device.clearProbes();
        device.setBusVoltage(false);
        device.runFor(DipMs);
        device.setBusVoltage(true);
        device.runFor(ReturnMs);
        CHECK(device.probes().stores == 0);
        CHECK(device.probes().stops == 0);
        CHECK(device.probes().recalls == 0);
        CHECK(device.contacts() == Output1);
    }
    SECTION("during the return time")
    {
        failWithOutput1(device);
        device.setBusVoltage(true);
        device.runFor(PartOfReturnMs);
        device.setBusVoltage(false);
        device.runFor(DipMs);
        device.setBusVoltage(true);
        device.runFor(PartOfReturnMs);
        CHECK(device.probes().recalls == 0);
        CHECK(device.probes().relayReleases == 0);
        CHECK(device.contacts() == 0);

        device.runFor(ReturnMs - PartOfReturnMs + StartMs);
        CHECK(device.probes().recalls == 1);
        CHECK(device.probes().begins == 1);
        CHECK(device.probes().relayReleases == 1);
        CHECK(device.contacts() == Output1);
    }
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - Damaged stored relay state", "[BUSFAIL]")
{
    // The check sum of the stored relay state does not fit: the start takes the default (all off) and starts once
    BusFailDevice device;
    failWithOutput1(device);
    uint8_t* stored = AppNovSetting.GetMemMapper()->memoryPtr(0, false);
    REQUIRE(stored != nullptr);
    stored[sizeof(ApplicationData)] ^= 0xFF; // the check sum behind the data

    device.setBusVoltage(true);
    device.runFor(ReturnMs + StartMs + StartMs); // Debug shows the damage with the info LED for 1 s
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().relayReleases == 1);
    CHECK(device.contacts() == 0);
    CHECK(bcu.applicationRunning());
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - Late main loop", "[BUSFAIL]")
{
    // The main loop comes long after the reported return (a long pass of it): it starts the application once
    BusFailDevice device;
    failWithOutput1(device);
    device.setBusVoltage(true);
    device.idle(ReturnMs + 3000);
    CHECK(device.probes().recalls == 0);

    device.passLoopNoApp();
    device.runFor(StartMs);
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().relayReleases == 1);
    CHECK(device.contacts() == Output1);
}
