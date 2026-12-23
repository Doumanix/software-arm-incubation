/*
 *  motor_operation.cpp - Operation of the motors of the rol-jal-bim112: travel, slats, extension, reversing pause,
 *                        start delay, stop and step
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "roljal_device.h"
#include "catch.hpp"
#include <sblib/timer.h>

namespace
{
    constexpr unsigned UP = 0;   //!< value of the objects "move up/down" and "step": up
    constexpr unsigned DOWN = 1; //!< value of the objects "move up/down" and "step": down

    constexpr unsigned UP_1 = 0x01;   //!< relay "up" of channel 1
    constexpr unsigned DOWN_1 = 0x02; //!< relay "down" of channel 1
    constexpr unsigned DOWN_2 = 0x08; //!< relay "down" of channel 2

    constexpr int TOP = 0;      //!< position of a channel at the top, slats open
    constexpr int BOTTOM = 255; //!< position of a channel at the bottom, slats closed
    constexpr int HALF = 128;   //!< position after half the travel time, of the 256 steps of a full travel
    constexpr unsigned POSITION_STEPS = 256;

    constexpr unsigned PASS_MS = 1; //!< a pass of the main loop
    constexpr unsigned MS_PER_S = 1000;
    constexpr unsigned PERCENT = 100;

    // Parameters of the channels A (shutter) and B (blind) as in the ETS project of the old test sequences; the
    // travel times there are 10 s up and 15 s down, the cases choose shorter ones
    constexpr uint8_t EXTENSION_A_PERCENT = 5;
    constexpr uint8_t EXTENSION_B_PERCENT = 10;
    constexpr uint16_t PAUSE_MS = 500;
    constexpr uint8_t ON_DELAY_MS = 200;
    constexpr uint16_t SHORT_MS = 200; //!< A: short operation, B: step of the slats
    constexpr uint16_t SLAT_MS = 1200;

    /** Channels A and B with the parameters of the old test sequences, C and D not active. */
    RolJalParameters channelsAB(const uint16_t openTimeS, const uint16_t closeTimeS)
    {
        RolJalChannel shutter;
        shutter.openTimeS = openTimeS;
        shutter.closeTimeS = closeTimeS;
        shutter.extensionPercent = EXTENSION_A_PERCENT;
        shutter.pauseChangeDirMs = PAUSE_MS;
        shutter.motorOnDelayMs = ON_DELAY_MS;
        shutter.shortTimeMs = SHORT_MS;
        RolJalChannel blind = shutter;
        blind.extensionPercent = EXTENSION_B_PERCENT;
        blind.slatTimeMs = SLAT_MS;

        RolJalParameters parameters;
        parameters.setChannel(1, shutter);
        parameters.setChannel(2, blind);
        parameters.disableChannel(3);
        parameters.disableChannel(4);
        parameters.enableCentral(1);
        parameters.enableCentral(2);
        return parameters;
    }

    /**
     * The application takes an end position when the position reaches the last of its 256 steps, up to one step
     * before the travel time is over. The cases check the end in the window of that step, not at the millisecond.
     */
    unsigned lastStepMs(const unsigned travelMs)
    {
        return travelMs / POSITION_STEPS;
    }

    /** Time of the last pass of the main loop, counted from the pass at the time switchedOn. */
    unsigned passTime(const unsigned switchedOn)
    {
        return millis() - PASS_MS - switchedOn;
    }

    /** Passes of the main loop until the channel is at the bottom, at most for the time. */
    void runToBottom(RolJalDevice& device, const unsigned channel, const unsigned limitMs)
    {
        for (unsigned ms = 0; (device.position(channel) != BOTTOM) && (ms < limitMs); ms += PASS_MS)
        {
            device.runFor(PASS_MS);
        }
    }

    /** Passes of the main loop until the channel is at the top, at most for the time. */
    void runToTop(RolJalDevice& device, const unsigned channel, const unsigned limitMs)
    {
        for (unsigned ms = 0; (device.position(channel) != TOP) && (ms < limitMs); ms += PASS_MS)
        {
            device.runFor(PASS_MS);
        }
    }
} // namespace

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL - Central down for all channels", "[MOTOR]")
{
    // The same travel time up and down; the extension with different times is checked by its own case
    constexpr unsigned TRAVEL_S = 3;
    constexpr unsigned TRAVEL_MS = TRAVEL_S * MS_PER_S;
    constexpr unsigned EXTENSION_A_MS = TRAVEL_MS * EXTENSION_A_PERCENT / PERCENT;
    constexpr unsigned EXTENSION_B_MS = TRAVEL_MS * EXTENSION_B_PERCENT / PERCENT;
    constexpr unsigned LIMIT_MS = ON_DELAY_MS + SLAT_MS + TRAVEL_MS + EXTENSION_B_MS;

    RolJalDevice device;
    device.powerUp(channelsAB(TRAVEL_S, TRAVEL_S));
    device.runFor(PAUSE_MS); // the channels start with the reversing pause (Channel::Channel())

    // Both relays "down" switch in the pass of the main loop that takes the central telegram
    const unsigned switchedOn = millis();
    device.receiveCentralUpDown(DOWN);
    CHECK(device.relays() == (DOWN_1 | DOWN_2));

    // After the start delay the blind B turns its slats first, the shutter A travels at once
    device.runFor(ON_DELAY_MS + SLAT_MS / 2);
    CHECK(device.slatPosition(2) == HALF);
    CHECK(device.position(2) == TOP);
    CHECK(device.position(1) > TOP);
    device.runFor(SLAT_MS / 2 - lastStepMs(SLAT_MS) - PASS_MS);
    CHECK(device.slatPosition(2) < BOTTOM);
    CHECK(device.position(2) == TOP);
    device.runFor(lastStepMs(SLAT_MS) + PASS_MS);
    CHECK(device.slatPosition(2) == BOTTOM);
    CHECK(device.relays() == (DOWN_1 | DOWN_2));

    // A reaches the bottom after its travel time and runs on for its extension of 5 %
    runToBottom(device, 1, LIMIT_MS);
    const unsigned bottomA = passTime(switchedOn);
    CHECK(bottomA >= ON_DELAY_MS + TRAVEL_MS - lastStepMs(TRAVEL_MS));
    CHECK(bottomA <= ON_DELAY_MS + TRAVEL_MS);
    device.runFor(EXTENSION_A_MS - PASS_MS);
    CHECK(device.relays() == (DOWN_1 | DOWN_2));
    device.runFor(PASS_MS);
    CHECK(device.relays() == DOWN_2);
    CHECK(device.position(1) == BOTTOM);

    // B reaches the bottom after slats and travel time and runs on for its extension of 10 %
    runToBottom(device, 2, LIMIT_MS);
    const unsigned bottomB = passTime(switchedOn);
    CHECK(bottomB >= ON_DELAY_MS + SLAT_MS - lastStepMs(SLAT_MS) + TRAVEL_MS - lastStepMs(TRAVEL_MS));
    CHECK(bottomB <= ON_DELAY_MS + SLAT_MS + TRAVEL_MS);
    device.runFor(EXTENSION_B_MS - PASS_MS);
    CHECK(device.relays() == DOWN_2);
    device.runFor(PASS_MS);
    CHECK(device.relays() == 0);
    CHECK(device.position(2) == BOTTOM);
    CHECK(device.slatPosition(2) == BOTTOM);
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL - Reversing pause and step of a shutter", "[MOTOR]")
{
    constexpr unsigned OPEN_S = 2;
    constexpr unsigned CLOSE_S = 3;
    constexpr unsigned OPEN_MS = OPEN_S * MS_PER_S;
    constexpr unsigned CLOSE_MS = CLOSE_S * MS_PER_S;
    constexpr unsigned EXTENSION_UP_MS = OPEN_MS * EXTENSION_A_PERCENT / PERCENT;

    RolJalDevice device;
    device.powerUp(channelsAB(OPEN_S, CLOSE_S));
    device.runFor(PAUSE_MS); // the channels start with the reversing pause (Channel::Channel())

    // Down: the relay switches at once, the shutter travels after the start delay and is half way down after
    // half its travel time down
    device.receiveUpDown(1, DOWN);
    CHECK(device.relays() == DOWN_1);
    device.runFor(ON_DELAY_MS + CLOSE_MS / 2 - PASS_MS);
    CHECK(device.position(1) < HALF);
    device.runFor(PASS_MS);
    CHECK(device.position(1) == HALF);
    CHECK(device.relays() == DOWN_1);

    // Stop, then up: the relay "up" waits for the reversing pause from the stop; the pause ends in a pass of the
    // main loop, the relay switches in the next one
    device.receiveStop(1);
    CHECK(device.relays() == 0);
    CHECK(device.position(1) == HALF);
    device.receiveUpDown(1, UP);
    device.runFor(PAUSE_MS - PASS_MS);
    CHECK(device.relays() == 0);
    device.runFor(PASS_MS);
    CHECK(device.relays() == UP_1);

    // Up from half way: at the top after the start delay and half the travel time up, then the extension of 5 %
    // of the travel time up
    device.runFor(ON_DELAY_MS + OPEN_MS / 2 - PASS_MS);
    CHECK(device.position(1) > TOP);
    device.runFor(PASS_MS);
    CHECK(device.position(1) == TOP);
    device.runFor(EXTENSION_UP_MS - PASS_MS);
    CHECK(device.relays() == UP_1);
    device.runFor(PASS_MS);
    CHECK(device.relays() == 0);

    // Down again after the reversing pause, half way down
    device.receiveUpDown(1, DOWN);
    device.runFor(PAUSE_MS - PASS_MS);
    CHECK(device.relays() == 0);
    device.runFor(PASS_MS);
    CHECK(device.relays() == DOWN_1);
    device.runFor(ON_DELAY_MS + CLOSE_MS / 2 - PASS_MS);
    CHECK(device.position(1) < HALF);
    device.runFor(PASS_MS);
    CHECK(device.position(1) == HALF);

    // "Step" while the shutter travels stops it
    device.receiveStep(1, DOWN);
    CHECK(device.relays() == 0);
    CHECK(device.position(1) == HALF);

    // "Step" at rest: short operation down after the reversing pause, the start delay and the short time
    device.receiveStep(1, DOWN);
    device.runFor(PAUSE_MS - PASS_MS);
    CHECK(device.relays() == 0);
    device.runFor(PASS_MS);
    CHECK(device.relays() == DOWN_1);
    device.runFor(ON_DELAY_MS + SHORT_MS - PASS_MS);
    CHECK(device.relays() == DOWN_1);
    device.runFor(PASS_MS);
    CHECK(device.relays() == 0);
    CHECK(device.position(1) > HALF);
}

TEST_CASE_METHOD(RolJalTestFixture, "ROL-JAL - Extension with different travel times up and down", "[MOTOR]")
{
    // The extension at an end position is the percentage of the travel time in the direction of the travel, as in
    // the test sequence of 2015 (travel time up 10 s, down 15 s). The times differ by a factor of 3 here, so the
    // extension down (300 ms) is far from the extension up (100 ms).
    constexpr unsigned OPEN_S = 2;
    constexpr unsigned CLOSE_S = 6;
    constexpr unsigned OPEN_MS = OPEN_S * MS_PER_S;
    constexpr unsigned CLOSE_MS = CLOSE_S * MS_PER_S;
    constexpr unsigned EXTENSION_UP_MS = OPEN_MS * EXTENSION_A_PERCENT / PERCENT;
    constexpr unsigned EXTENSION_DOWN_MS = CLOSE_MS * EXTENSION_A_PERCENT / PERCENT;

    RolJalDevice device;
    device.powerUp(channelsAB(OPEN_S, CLOSE_S));
    device.runFor(PAUSE_MS); // the channels start with the reversing pause (Channel::Channel())

    // Down from the top: at the bottom after the start delay and the travel time down
    const unsigned switchedOnDown = millis();
    device.receiveUpDown(1, DOWN);
    CHECK(device.relays() == DOWN_1);
    runToBottom(device, 1, ON_DELAY_MS + CLOSE_MS + EXTENSION_DOWN_MS);
    const unsigned bottom = passTime(switchedOnDown);
    CHECK(bottom >= ON_DELAY_MS + CLOSE_MS - lastStepMs(CLOSE_MS));
    CHECK(bottom <= ON_DELAY_MS + CLOSE_MS);

    // The extension down is the share of the travel time down
    device.runFor(EXTENSION_DOWN_MS - PASS_MS);
    CHECK(device.relays() == DOWN_1);
    device.runFor(PASS_MS);
    CHECK(device.relays() == 0);
    CHECK(device.position(1) == BOTTOM);

    // Up from the bottom after the reversing pause: at the top after the start delay and the travel time up
    device.receiveUpDown(1, UP);
    device.runFor(PAUSE_MS - PASS_MS);
    CHECK(device.relays() == 0);
    device.runFor(PASS_MS);
    CHECK(device.relays() == UP_1);
    const unsigned switchedOnUp = millis() - PASS_MS;
    runToTop(device, 1, ON_DELAY_MS + OPEN_MS + EXTENSION_UP_MS);
    const unsigned top = passTime(switchedOnUp);
    CHECK(top >= ON_DELAY_MS + OPEN_MS - lastStepMs(OPEN_MS));
    CHECK(top <= ON_DELAY_MS + OPEN_MS);

    // The extension up is the share of the travel time up
    device.runFor(EXTENSION_UP_MS - PASS_MS);
    CHECK(device.relays() == UP_1);
    device.runFor(PASS_MS);
    CHECK(device.relays() == 0);
    CHECK(device.position(1) == TOP);
}
