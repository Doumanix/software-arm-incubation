/*
 *  test_led.cpp - The function "LED output": what the LED does with the value of the object.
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
    constexpr unsigned HALF_PERIOD_MS = 500;                                 //!< blinking: the time on and the time off
    constexpr unsigned PULSE_MS = 500;                                       //!< the pulse of "pulse 0.5 s"
    constexpr unsigned UNDEFINED_PULSE_MS = 50;                              //!< the short pulse of the undefined state
    constexpr unsigned UNDEFINED_PERIOD_MS = 2000;                           //!< from a short pulse to the next one
    constexpr unsigned SETTLE_MS = UNDEFINED_PERIOD_MS + UNDEFINED_PULSE_MS; //!< more than a period of the pulses
    constexpr unsigned CLOSE_TO_END_MS = 1;

    /// The value of the object that drives the LED with the code of "Output active at"
    unsigned drivingValue(const uint8_t activeAt)
    {
        if (activeAt == LedCode::ACTIVE_AT_ZERO)
        {
            return 0;
        }
        return 1;
    }

    /// The other value
    unsigned otherValue(const uint8_t activeAt)
    {
        if (activeAt == LedCode::ACTIVE_AT_ZERO)
        {
            return 1;
        }
        return 0;
    }

    void startLed(In2Device& device, const LedSetup& setup)
    {
        startLedDevice(device, ledImage(LED_CHANNEL, setup), ledObjects(LED_CHANNEL));
    }

    /// Lets the time pass until the last millisecond before @p periodMs have passed since @p passedMs
    void advanceToEndOf(In2Device& device, const unsigned periodMs, const unsigned passedMs)
    {
        device.advance(periodMs - passedMs - CLOSE_TO_END_MS);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "LED output: The LED shines while the object has the value that drives it", "[switch]")
{
    const uint8_t activeAt = GENERATE(LedCode::ACTIVE_AT_ONE, LedCode::ACTIVE_AT_ZERO);
    In2Device device;
    startLed(device, LedSetup{activeAt, LedCode::BEHAVIOUR_STEADY, LedCode::UNDEFINED_OFF});
    CHECK(device.pinIsOutput(LED_CHANNEL));
    CHECK_FALSE(ledLit(device, LED_CHANNEL));

    receiveLedValue(device, LED_CHANNEL, drivingValue(activeAt));
    CHECK(ledLit(device, LED_CHANNEL));
    receiveLedValue(device, LED_CHANNEL, otherValue(activeAt));
    CHECK_FALSE(ledLit(device, LED_CHANNEL));
    receiveLedValue(device, LED_CHANNEL, drivingValue(activeAt));
    CHECK(ledStays(device, LED_CHANNEL, true, SETTLE_MS));
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "LED output: Blinking is 500 ms on and 500 ms off and a telegram does not disturb it",
                 "[switch]")
{
    In2Device device;
    startLed(device, LedSetup{LedCode::ACTIVE_AT_ONE, LedCode::BEHAVIOUR_BLINKING, LedCode::UNDEFINED_OFF});

    receiveLedValue(device, LED_CHANNEL, 1); // the rhythm begins with "on"
    CHECK(ledLit(device, LED_CHANNEL));
    advanceToEndOf(device, HALF_PERIOD_MS, 0);
    CHECK(ledLit(device, LED_CHANNEL));
    device.advance(CLOSE_TO_END_MS);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));
    advanceToEndOf(device, HALF_PERIOD_MS, 0);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));
    device.advance(CLOSE_TO_END_MS);
    CHECK(ledLit(device, LED_CHANNEL)); // the second period

    // A telegram with the same state in the second period does not start it again
    constexpr unsigned BEFORE_TELEGRAM_MS = 250;
    device.advance(BEFORE_TELEGRAM_MS);
    receiveLedValue(device, LED_CHANNEL, 1);
    CHECK(ledLit(device, LED_CHANNEL));
    advanceToEndOf(device, HALF_PERIOD_MS, BEFORE_TELEGRAM_MS);
    CHECK(ledLit(device, LED_CHANNEL));
    device.advance(CLOSE_TO_END_MS);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));

    // A telegram that does not drive the LED ends the blinking in the middle of a period
    advanceToEndOf(device, HALF_PERIOD_MS, 0);
    device.advance(CLOSE_TO_END_MS);
    REQUIRE(ledLit(device, LED_CHANNEL));
    device.advance(BEFORE_TELEGRAM_MS);
    receiveLedValue(device, LED_CHANNEL, 0);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));
    CHECK(ledStays(device, LED_CHANNEL, false, SETTLE_MS));
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "LED output: A pulse lasts 500 ms, starts again and ends with another value",
                 "[switch]")
{
    constexpr unsigned BEFORE_TELEGRAM_MS = 300;
    In2Device device;
    startLed(device, LedSetup{LedCode::ACTIVE_AT_ONE, LedCode::BEHAVIOUR_PULSE, LedCode::UNDEFINED_OFF});

    receiveLedValue(device, LED_CHANNEL, 1);
    CHECK(ledLit(device, LED_CHANNEL));
    advanceToEndOf(device, PULSE_MS, 0);
    CHECK(ledLit(device, LED_CHANNEL));
    device.advance(CLOSE_TO_END_MS);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));

    // The same value again starts the pulse again, it lasts 500 ms from the second telegram
    receiveLedValue(device, LED_CHANNEL, 1);
    device.advance(BEFORE_TELEGRAM_MS);
    receiveLedValue(device, LED_CHANNEL, 1);
    advanceToEndOf(device, PULSE_MS, 0);
    CHECK(ledLit(device, LED_CHANNEL));
    device.advance(CLOSE_TO_END_MS);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));

    // The other value ends the pulse at once
    receiveLedValue(device, LED_CHANNEL, 1);
    device.advance(BEFORE_TELEGRAM_MS);
    REQUIRE(ledLit(device, LED_CHANNEL));
    receiveLedValue(device, LED_CHANNEL, 0);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));
    CHECK(ledStays(device, LED_CHANNEL, false, SETTLE_MS));
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "LED output: An undefined object state keeps the LED off", "[switch]")
{
    In2Device device;
    startLed(device, LedSetup{LedCode::ACTIVE_AT_ONE, LedCode::BEHAVIOUR_STEADY, LedCode::UNDEFINED_OFF});
    CHECK(device.pinIsOutput(LED_CHANNEL));
    CHECK(ledStays(device, LED_CHANNEL, false, SETTLE_MS));
}

TEST_CASE_METHOD(In2TestFixture, "LED output: The short pulse of the undefined state ends with the first telegram",
                 "[switch]")
{
    constexpr unsigned INTO_PULSE_MS = 10; //!< after the start of the second pulse
    const bool firstDrives = GENERATE(true, false);
    In2Device device;
    startLed(device, LedSetup{LedCode::ACTIVE_AT_ONE, LedCode::BEHAVIOUR_STEADY, LedCode::UNDEFINED_PULSE});

    // 50 ms on at the start and then every 2 s
    CHECK(ledLit(device, LED_CHANNEL));
    advanceToEndOf(device, UNDEFINED_PULSE_MS, 0);
    CHECK(ledLit(device, LED_CHANNEL));
    device.advance(CLOSE_TO_END_MS);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));
    advanceToEndOf(device, UNDEFINED_PERIOD_MS, UNDEFINED_PULSE_MS);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));
    device.advance(CLOSE_TO_END_MS);
    CHECK(ledLit(device, LED_CHANNEL));

    // The first telegram ends it in the middle of a pulse, whether it drives the LED or not
    device.advance(INTO_PULSE_MS - 1);
    REQUIRE(ledLit(device, LED_CHANNEL));
    receiveLedValue(device, LED_CHANNEL, firstDrives);
    CHECK(ledLit(device, LED_CHANNEL) == firstDrives);
    CHECK(ledStays(device, LED_CHANNEL, firstDrives, SETTLE_MS));
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "LED output: A telegram acts in the start-up delay", "[switch]")
{
    constexpr unsigned DELAY_MS = DEFAULT_STARTUP_DELAY_S * MS_PER_SECOND;
    In2Device device;
    startLed(device, LedSetup{LedCode::ACTIVE_AT_ONE, LedCode::BEHAVIOUR_BLINKING, LedCode::UNDEFINED_OFF});

    receiveLedValue(device, LED_CHANNEL, 1);
    CHECK(ledLit(device, LED_CHANNEL));
    advanceToEndOf(device, HALF_PERIOD_MS, 0);
    device.advance(CLOSE_TO_END_MS);
    CHECK_FALSE(ledLit(device, LED_CHANNEL)); // the blinking runs in the delay as well
    device.advance(DELAY_MS, LED_OBSERVE_STEP_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "LED output: A code that is not known keeps the LED off", "[switch]")
{
    struct UnknownCode
    {
        uint32_t offset;
        uint8_t code;
    };
    constexpr uint8_t FIRST_UNKNOWN_ACTIVE_AT = 2;
    constexpr uint8_t FIRST_UNKNOWN_BEHAVIOUR = 3;
    constexpr uint8_t FIRST_UNKNOWN_UNDEFINED = 2;
    constexpr uint8_t LAST_CODE = 255;
    const UnknownCode unknown = GENERATE(values<UnknownCode>({{ChannelOffset::LED_ACTIVE_AT, FIRST_UNKNOWN_ACTIVE_AT},
                                                              {ChannelOffset::LED_ACTIVE_AT, LAST_CODE},
                                                              {ChannelOffset::LED_BEHAVIOUR, FIRST_UNKNOWN_BEHAVIOUR},
                                                              {ChannelOffset::LED_BEHAVIOUR, LAST_CODE},
                                                              {ChannelOffset::LED_UNDEFINED, FIRST_UNKNOWN_UNDEFINED},
                                                              {ChannelOffset::LED_UNDEFINED, LAST_CODE}}));
    ParameterImage image = ledImage(LED_CHANNEL, LedSetup{});
    image.setChannelOctet(LED_CHANNEL, unknown.offset, unknown.code);
    In2Device device;
    startLedDevice(device, image, ledObjects(LED_CHANNEL));
    REQUIRE(device.pinIsOutput(LED_CHANNEL));

    CHECK(ledStays(device, LED_CHANNEL, false, SETTLE_MS));
    receiveLedValue(device, LED_CHANNEL, 1);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));
    receiveLedValue(device, LED_CHANNEL, 0);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));
    CHECK(ledStays(device, LED_CHANNEL, false, UNDEFINED_PULSE_MS));
}

TEST_CASE_METHOD(In2TestFixture, "LED output: An object that is not a 1 bit object keeps the LED off", "[switch]")
{
    In2Device device;
    startLedDevice(device,
                   ledImage(LED_CHANNEL,
                            LedSetup{LedCode::ACTIVE_AT_ONE, LedCode::BEHAVIOUR_STEADY, LedCode::UNDEFINED_PULSE}),
                   ledObjects(LED_CHANNEL, BYTE_1));
    REQUIRE(device.pinIsOutput(LED_CHANNEL));
    CHECK_FALSE(ledLit(device, LED_CHANNEL));

    receiveLedValue(device, LED_CHANNEL, 1);
    CHECK_FALSE(ledLit(device, LED_CHANNEL));
    CHECK(ledStays(device, LED_CHANNEL, false, SETTLE_MS));
}

TEST_CASE_METHOD(In2TestFixture, "LED output: The main type 255 alone is no LED output and stays silent", "[switch]")
{
    ParameterImage image = ledImage(LED_CHANNEL, LedSetup{});
    image.setChannelOctet(LED_CHANNEL, ChannelOffset::LED_SELECTION, 0);
    In2Device device;
    startLedDevice(device, image, ledObjects(LED_CHANNEL));
    device.advance(SETTLE_MS, LED_OBSERVE_STEP_MS);

    CHECK_FALSE(device.pinIsOutput(LED_CHANNEL));
    CHECK(device.pinHasPullUp(LED_CHANNEL));
    device.moveContact(LED_CHANNEL, true);
    device.moveContact(LED_CHANNEL, false);
    receiveLedValue(device, LED_CHANNEL, 1);
    CHECK_FALSE(device.pinIsOutput(LED_CHANNEL));
    CHECK(device.sentCount() == 0);
}
