/*
 *  test_led_pin.cpp - The function "LED output": the pin of the channel, input or output.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"
#include "led_support.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr uint8_t LED_CHANNEL = 0;
    constexpr unsigned MS_PER_SECOND = 1000;
    constexpr unsigned UNDEFINED_PULSE_MS = 50;
    constexpr unsigned UNDEFINED_PERIOD_MS = 2000;
    constexpr unsigned STOP_CALLS = 3;

    const LedSetup STEADY_WITH_PULSE{LedCode::ACTIVE_AT_ONE, LedCode::BEHAVIOUR_STEADY, LedCode::UNDEFINED_PULSE};

    /// The image of a channel that sends 1 on its object when its contact closes
    ParameterImage switchImage()
    {
        ParameterImage image;
        image.setWord(ParameterOffset::STARTUP_DELAY, 0);
        image.setSwitch(LED_CHANNEL, Trigger::Closing, true);
        return image;
    }

    std::vector<GroupObjectSetup> switchObjects()
    {
        return {groupObject(channelObject(LED_CHANNEL, OBJECT_SWITCH), FLAGS_READ_COMM_TRANS)};
    }

    /// A download while the application does not run; the firmware restarts when it is over and reads the parameters
    void downloadAndRun(In2Device& device, const ParameterImage& image, const std::vector<GroupObjectSetup>& objects)
    {
        device.stopApplication();
        device.download(image, objects);
        device.restartFirmware();
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "LED output: No pin is an output before valid parameters are loaded", "[switch]")
{
    const bool loaded = GENERATE(false, true);
    In2Device device;
    if (loaded)
    {
        ParameterImage image = ledImage(LED_CHANNEL, LedSetup{});
        image.truncate(ParameterOffset::SEGMENT_SIZE - 1); // a download that is not valid
        device.download(image, ledObjects(LED_CHANNEL));
    }
    device.powerUp();
    device.advance(MS_PER_SECOND);

    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        CHECK_FALSE(device.pinIsOutput(channel));
    }
}

TEST_CASE_METHOD(In2TestFixture, "LED output: The pin becomes an output at the low level", "[switch]")
{
    In2Device device;
    REQUIRE(device.pinHigh(LED_CHANNEL)); // the contact is open: the pin is high
    // The undefined state is off: the level of the pin is the one it got when it became an output
    startLedDevice(device, ledImage(LED_CHANNEL, LedSetup{}), ledObjects(LED_CHANNEL));

    CHECK(device.pinIsOutput(LED_CHANNEL));
    CHECK_FALSE(device.pinHigh(LED_CHANNEL));
    for (uint8_t channel = 1; channel < CHANNELS; channel++)
    {
        CHECK_FALSE(device.pinIsOutput(channel)); // the other channels are inputs
    }
}

TEST_CASE_METHOD(In2TestFixture, "LED output: Stopping the application and a download turn the LED off", "[switch]")
{
    const ParameterImage image = ledImage(LED_CHANNEL, STEADY_WITH_PULSE);
    In2Device device;
    startLedDevice(device, image, ledObjects(LED_CHANNEL));
    receiveLedValue(device, LED_CHANNEL, 1);
    REQUIRE(ledLit(device, LED_CHANNEL));

    // The loop without application calls it in every pass
    for (unsigned call = 0; call < STOP_CALLS; call++)
    {
        device.stopApplication();
        CHECK(device.pinIsOutput(LED_CHANNEL));
        CHECK_FALSE(device.pinHigh(LED_CHANNEL));
    }

    // The same parameters again: the value of the object is undefined again, the LED gives its short pulses and the
    // value 1 of the object before does not light it
    downloadAndRun(device, image, ledObjects(LED_CHANNEL));
    CHECK(ledLit(device, LED_CHANNEL));
    device.advance(UNDEFINED_PULSE_MS);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));
    device.advance(UNDEFINED_PERIOD_MS - UNDEFINED_PULSE_MS);
    CHECK(ledLit(device, LED_CHANNEL));
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "LED output: A channel that is switched to Switch and back is an input and an output",
                 "[switch]")
{
    In2Device device;
    startLedDevice(device, ledImage(LED_CHANNEL, LedSetup{}), ledObjects(LED_CHANNEL));
    receiveLedValue(device, LED_CHANNEL, 1);
    REQUIRE(ledLit(device, LED_CHANNEL));

    downloadAndRun(device, switchImage(), switchObjects());
    CHECK_FALSE(device.pinIsOutput(LED_CHANNEL));
    CHECK(device.pinHasPullUp(LED_CHANNEL));
    // The emulated pin has no pull-up and is still low from the LED: the pull-up lifts it, the contact opens
    device.moveContact(LED_CHANNEL, false);
    device.clearSent();
    device.moveContact(LED_CHANNEL, true);
    CHECK(device.written(channelObject(LED_CHANNEL, OBJECT_SWITCH)) == std::vector<unsigned>{1});
    device.moveContact(LED_CHANNEL, false);

    downloadAndRun(device, ledImage(LED_CHANNEL, LedSetup{}), ledObjects(LED_CHANNEL));
    CHECK(device.pinIsOutput(LED_CHANNEL));
    CHECK_FALSE(device.pinHigh(LED_CHANNEL));
    receiveLedValue(device, LED_CHANNEL, 1);
    CHECK(ledLit(device, LED_CHANNEL));
}
