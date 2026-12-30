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
#include <sblib/digital_pin.h>
#include <sblib/io_pin_names.h>

extern NonVolatileSetting AppNovSetting;

namespace
{
    constexpr unsigned Up1 = 0x01;      //!< relay "up" of channel 1
    constexpr unsigned Down1 = 0x02;    //!< relay "down" of channel 1
    constexpr unsigned FailureMs = 50;  //!< longer than the failure time of the monitor (20 ms)
    constexpr unsigned ReturnMs = 1600; //!< longer than the return time of the monitor (1500 ms)
    constexpr unsigned StartMs = 1000;  //!< longer than the start of the application
    constexpr unsigned MoveMs = 11000;  //!< channel 1 moves down from 0 to the bottom (10 s) and stops
    constexpr int Bottom = 255;         //!< position at the bottom

    /**
     * Started, channel 1 moved down to the bottom and stopped, then a qualified failure: the stored position of
     * channel 1. A motor running at the failure would keep its relay pin high, the application does not switch it off.
     */
    int failAfterMove(RolJalDevice& device)
    {
        device.powerUp(RolJalParameters());
        device.receiveUpDown(1, 1);
        device.runFor(MoveMs);
        REQUIRE(device.relays() == 0);
        const int moved = device.position(1);
        REQUIRE(moved == Bottom);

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
    CHECK(device.position(1) == moved);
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

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - The ADC interrupt only reports the return", "[BUSFAIL]")
{
    // The ADC interrupt only reports the return, the first pass of the main loop starts the application once:
    // recall, bcu.begin(), initApplication(). Through loop_noapp() (the BCU is stopped) and through loop() alike.
    RolJalDevice device;
    const int moved = failAfterMove(device);

    device.qualifiedReturn();
    CHECK(device.probes().recalls == 0);
    CHECK(device.probes().begins == 0);
    CHECK(device.probes().inits == 0);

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
    CHECK(device.probes().inits == 1);
    CHECK(device.position(1) == moved);
    CHECK(bcu.applicationRunning());

    // Further passes of both loops do not start it again
    device.passLoop();
    device.passLoopNoApp();
    device.runFor(StartMs);
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().inits == 1);
    CHECK(device.probes().stops == 0);
    CHECK(device.relays() == 0);
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Failure before the return is taken up", "[BUSFAIL]")
{
    // A failure after the report and before the main loop takes it up voids the report: no start, no second storing
    // of the positions, no second stop of the BCU. The next return starts once.
    RolJalDevice device;
    const int moved = failAfterMove(device);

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
    CHECK(device.probes().inits == 0);
    CHECK(device.probes().stores == 0);
    CHECK(device.probes().stops == 0);

    device.qualifiedReturn();
    device.passLoopNoApp();
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().inits == 1);
    CHECK(device.position(1) == moved);
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - A falling voltage defers the return", "[BUSFAIL]")
{
    // Reported return, then the voltage falls again, not long enough for a failure (20 ms): the main loop leaves the
    // return for later and takes it up when the voltage fits again
    RolJalDevice device;
    failAfterMove(device);

    device.qualifiedReturn();
    device.setBusVoltage(false);
    device.sampleNow();
    device.passLoopNoApp();
    device.passLoopNoApp();
    CHECK(device.probes().recalls == 0);
    CHECK(device.probes().inits == 0);

    device.setBusVoltage(true);
    device.runFor(5);
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().inits == 1);
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Failure during the start", "[BUSFAIL]")
{
    // The main loop has taken up the return and starts the application, then the bus voltage fails again. The ADC
    // interrupt only switches off the outputs: no motor order, the stored positions stay, the BCU is stopped once, by
    // the main loop and not inside bcu.begin(). The next return starts the application once.
    RolJalDevice device;
    const int moved = failAfterMove(device);
    device.qualifiedReturn();

    unsigned begins = 1;
    unsigned inits = 1;
    unsigned stops = 1;
    SECTION("while the stored positions are read")
    {
        device.at(StartPoint::AfterRecall, [&device]() { device.qualifiedFailure(); });
        begins = 0;
        inits = 0;
        stops = 0;
    }
    SECTION("inside bcu.begin()")
    {
        device.at(StartPoint::InsideBegin, [&device]() { device.qualifiedFailure(); });
        inits = 0;
    }
    SECTION("after bcu.begin()")
    {
        device.at(StartPoint::AfterBegin, [&device]() { device.qualifiedFailure(); });
        inits = 0;
    }
    SECTION("inside initApplication()")
    {
        device.at(StartPoint::InsideInit, [&device]() { device.qualifiedFailure(); });
    }
    SECTION("just before the release")
    {
        device.at(StartPoint::AfterInit, [&device]() {
            device.at(StartPoint::Lock, [&device]() { device.qualifiedFailure(); });
        });
    }
    device.passLoopNoApp();
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == begins);
    CHECK(device.probes().inits == inits);
    CHECK(device.probes().stores == 0);
    CHECK(device.probes().stops == stops);
    CHECK(device.probes().stopsInsideBegin == 0);
    CHECK(device.relays() == 0);
    CHECK_FALSE(bcu.applicationRunning());

    device.runFor(FailureMs);
    CHECK(device.probes().stores == 0);
    CHECK(device.relays() == 0);

    device.setBusVoltage(true);
    device.runFor(ReturnMs + StartMs);
    CHECK(device.probes().recalls == 2);
    CHECK(device.probes().begins == begins + 1);
    CHECK(device.probes().inits == inits + 1);
    CHECK(device.probes().stores == 0);
    CHECK(device.probes().stops == stops);
    CHECK(device.position(1) == moved);
    CHECK(bcu.applicationRunning());
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - No motor order before the release", "[BUSFAIL]")
{
    // A telegram "up" for channel 1 arrives while the start runs. The channel starts its motor only after the release
    // at the end of the start, in loop(); with a failure before the release never.
    RolJalDevice device;
    failAfterMove(device);
    device.qualifiedReturn();

    unsigned relaysAtRelease = 0xFF;
    SECTION("release")
    {
        device.at(StartPoint::AfterInit, [&device, &relaysAtRelease]() {
            device.receiveUpDownDuringStart(1, 0);
            device.at(StartPoint::Masked, [&device, &relaysAtRelease]() { relaysAtRelease = device.relays(); });
        });
        device.passLoopNoApp();
        CHECK(relaysAtRelease == 0);
        CHECK(device.relays() == 0);
        CHECK(bcu.applicationRunning());

        device.runFor(StartMs);
        CHECK(device.relays() == Up1);
    }
    SECTION("failure before the release")
    {
        device.at(StartPoint::AfterInit, [&device]() {
            device.receiveUpDownDuringStart(1, 0);
            device.at(StartPoint::Lock, [&device]() { device.qualifiedFailure(); });
        });
        device.passLoopNoApp();
        CHECK(device.relays() == 0);
        CHECK_FALSE(bcu.applicationRunning());

        device.runFor(StartMs);
        CHECK(device.relays() == 0);
        CHECK(device.probes().stops == 1);
    }
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Failure at the release", "[BUSFAIL]")
{
    // The failure comes while the start releases the channels with interrupts masked: it waits until the release,
    // then saves the positions and stops as in operation
    RolJalDevice device;
    const int moved = failAfterMove(device);
    device.qualifiedReturn();
    device.at(StartPoint::AfterInit, [&device]() {
        device.at(StartPoint::Masked, [&device]() { device.qualifiedFailure(); });
    });
    device.passLoopNoApp();
    CHECK(device.probes().interruptsHeld == 1);
    CHECK(device.probes().inits == 1);
    CHECK(device.probes().stores == 1);
    CHECK(device.probes().stops == 1);
    CHECK(device.relays() == 0);

    device.setBusVoltage(true);
    device.runFor(ReturnMs + StartMs);
    CHECK(device.probes().inits == 2);
    CHECK(device.position(1) == moved);
    CHECK(bcu.applicationRunning());
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Failure and return during the cold start", "[BUSFAIL]")
{
    // A qualified failure and return while setup() starts the application: setup() ends its start without release
    // and stops the BCU, the main loop takes up the return and starts the application once
    RolJalDevice device;
    device.at(StartPoint::AfterRecall, [&device]() {
        device.qualifiedFailure();
        device.qualifiedReturn();
    });
    device.powerUp(RolJalParameters());
    CHECK(device.probes().recalls == 2);
    CHECK(device.probes().begins == 2);
    CHECK(device.probes().inits == 2);
    CHECK(device.probes().stops == 1);
    CHECK(device.probes().stopsInsideBegin == 0);
    CHECK(device.probes().stores == 0);
    CHECK(bcu.applicationRunning());

    device.clearProbes();
    device.runFor(ReturnMs + StartMs);
    CHECK(device.probes().recalls == 0);
    CHECK(device.probes().inits == 0);
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Cold start without bus voltage", "[BUSFAIL]")
{
    // The bus voltage is missing when setup() starts the monitor and comes after the failure time: the monitor reports
    // a failure and a return while setup() waits for the bus voltage. The stored position (channel 1 at the bottom)
    // stays, the main loop starts the application once with it.
    constexpr unsigned LOW_SAMPLES = 200; //!< more than the first 100 samples of the monitor and its failure time
    RolJalDevice device;
    unsigned lowSamples = 0;
    unsigned preparedStores = 0;
    WaitHook busVoltage(
            [&device, &lowSamples, &preparedStores](bool)
            {
                if ((device.probes().monitorStarts == 0) || (lowSamples == LOW_SAMPLES))
                {
                    return false;
                }
                if (lowSamples == 0)
                {
                    // The cold start has erased the flash: construct the bus fail storage now, as the device does
                    // before setup() reads it (StartPoint::BeforeRecall), and store channel 1 at the bottom
                    busFailReach(StartPoint::BeforeRecall);
                    ApplicationData stored = {};
                    stored.channelPositions[0] = Bottom;
                    REQUIRE(AppNovSetting.StoreApplData(reinterpret_cast<unsigned char*>(&stored), sizeof(stored)));
                    preparedStores = device.probes().stores;
                    device.setBusVoltage(false);
                }
                lowSamples++;
                if (lowSamples == LOW_SAMPLES)
                {
                    device.setBusVoltage(true);
                }
                return false;
            });

    device.powerUp(RolJalParameters());
    REQUIRE(lowSamples == LOW_SAMPLES);
    CHECK(device.probes().monitorStarts == 1);
    CHECK(device.probes().stores == preparedStores);
    CHECK(device.probes().recalls == 2);
    CHECK(device.probes().begins == 2);
    CHECK(device.probes().inits == 2);
    CHECK(device.probes().stops == 1);
    CHECK(device.probes().stopsInsideBegin == 0);
    CHECK(device.position(1) == Bottom);
    CHECK(bcu.applicationRunning());

    device.clearProbes();
    device.runFor(ReturnMs + StartMs);
    CHECK(device.probes().stores == 0);
    CHECK(device.probes().inits == 0);
    CHECK(device.relays() == 0);
    CHECK(device.position(1) == Bottom);
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Late main loop", "[BUSFAIL]")
{
    // The main loop comes long after the reported return (a long pass of it): it starts the application once
    RolJalDevice device;
    failAfterMove(device);
    device.setBusVoltage(true);
    device.idle(ReturnMs + 3000);
    CHECK(device.probes().recalls == 0);

    device.passLoopNoApp();
    device.runFor(StartMs);
    CHECK(device.probes().recalls == 1);
    CHECK(device.probes().begins == 1);
    CHECK(device.probes().inits == 1);
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Both loops sleep during a failure", "[BUSFAIL]")
{
    // While the application is stopped, the loops do nothing but wait for the next interrupt: no hand actuation,
    // no PWM pin, one millisecond per pass
    RolJalDevice device;
    failAfterMove(device);
    const unsigned before = millis();
    device.passLoopNoApp();
    device.passLoop();
    CHECK(millis() == before + 2);
    CHECK(device.relays() == 0);
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL BUSFAIL - Relays off while stopped", "[BUSFAIL]")
{
    // While the BCU is stopped the main loop runs loop_noapp(), which keeps the PWM pin high: all relays off, after a
    // failure in operation and after a failure during the start. The start after the return sets the PWM up again.
    RolJalDevice device;
    failAfterMove(device);
    SECTION("failure in operation")
    {
        device.runFor(FailureMs);
    }
    SECTION("failure during the start")
    {
        device.qualifiedReturn();
        device.at(StartPoint::AfterInit, [&device]() { device.qualifiedFailure(); });
        device.runFor(FailureMs);
        CHECK(device.probes().inits == 1);
    }
    CHECK_FALSE(bcu.applicationRunning());
    CHECK(digitalRead(PIN_PWM) == 1);

    device.setBusVoltage(true);
    device.runFor(ReturnMs + StartMs);
    CHECK(bcu.applicationRunning());
    device.receiveUpDown(1, 0);
    device.runFor(StartMs);
    CHECK(device.relays() == Up1);
}
