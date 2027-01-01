/*
 *  test_counter_variant.cpp - The function "Counting" on the last input of the device.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_support.h"
#include "in2_device.h"
#include "in2_fixture.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr uint8_t LAST_CHANNEL = CHANNELS - 1;
    constexpr uint16_t PULSE_TELEGRAM = 1; //!< the threshold that makes the 1 bit counter a pulse telegram
} // namespace

TEST_CASE_METHOD(In2TestFixture, "The last input of the device counts and sends like the first one", "[counter]")
{
    CounterSetup setup;
    setup.divisor = PULSE_TELEGRAM;
    ParameterImage image;
    setCounter(image, LAST_CHANNEL, setup);
    In2Device device;
    startCounterDevice(device, image, counterObjects(BIT_1));

    sendImpulses(device, LAST_CHANNEL, 1);
    CHECK(counterWrites(device, LAST_CHANNEL, OBJECT_COUNTER) == std::vector<std::vector<uint8_t>>{{1}});
    CHECK(device.sentCount() == 1);
}
