/*
 *  test_led_variant.cpp - The function "LED output" on the last input of the devices with four and six inputs.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"
#include "led_support.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

TEST_CASE_METHOD(In2TestFixture, "LED output: The last input of the device drives its own pin", "[switch]")
{
    constexpr uint8_t LAST_CHANNEL = CHANNELS - 1;
    In2Device device;
    startLedDevice(device, ledImage(LAST_CHANNEL, LedSetup{}), ledObjects(LAST_CHANNEL));

    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        CHECK(device.pinIsOutput(channel) == (channel == LAST_CHANNEL));
    }
    CHECK_FALSE(ledLit(device, LAST_CHANNEL));
    receiveLedValue(device, LAST_CHANNEL, 1);
    CHECK(ledLit(device, LAST_CHANNEL));
    receiveLedValue(device, LAST_CHANNEL, 0);
    CHECK_FALSE(ledLit(device, LAST_CHANNEL));
    CHECK(device.sentCount() == 0);
}
