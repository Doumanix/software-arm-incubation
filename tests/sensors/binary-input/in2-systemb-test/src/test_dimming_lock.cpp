/*
 *  test_dimming_lock.cpp - The function "Dimming": the lock object.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned DEBOUNCE_MS = DEFAULT_DEBOUNCE_TIME_MS;
    constexpr unsigned MARGIN_MS = 4;          //!< the application runs in steps of 1 ms
    constexpr unsigned LONG_KEYPRESS_MS = 500; //!< the basic setting of the product, 33268 = 0.5 s
    constexpr unsigned SHORT_KEYPRESS_MS = 100;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;

    // Values of the relative dimming object with the settings of the product: ETS value 1 and 9
    constexpr unsigned BRIGHTER = 9;
    constexpr unsigned STOP = 0;

    using Values = std::vector<unsigned>;

    Values commands(const In2Device& device, const uint8_t channel)
    {
        return device.written(channelObject(channel, OBJECT_DIM_COMMAND));
    }

    Values switched(const In2Device& device, const uint8_t channel)
    {
        return device.written(channelObject(channel, OBJECT_SWITCH));
    }

    void lock(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_LOCK)), value);
    }

    void holdKey(In2Device& device, const uint8_t channel, const unsigned heldMs)
    {
        device.setContact(channel, true);
        device.advance(heldMs);
        device.setContact(channel, false);
        device.advance(DEBOUNCE_MS + MARGIN_MS);
    }

    /// Both inputs dim on their own, the lock object works on both
    void startDimming(In2Device& device, const bool lockWorks = true)
    {
        ParameterImage image;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            image.setDimming(channel, DimInput::Single);
            if (lockWorks)
            {
                image.setLock(channel, LockBehaviour::NoAction);
            }
        }
        device.download(image, singleDimmingObjects());
        device.startUp();
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "A locked input sends nothing until it is released", "[dimming-lock]")
{
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    startDimming(device);

    lock(device, channel, LOCKED);
    holdKey(device, channel, SHORT_KEYPRESS_MS);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);

    lock(device, channel, RELEASED);
    CHECK(device.sentCount() == 0);
    holdKey(device, channel, SHORT_KEYPRESS_MS);
    CHECK(switched(device, channel) == Values{1});
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, channel).size() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "The lock of one input does not lock the other", "[dimming-lock]")
{
    In2Device device;
    startDimming(device);

    lock(device, 0, LOCKED);
    holdKey(device, 1, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, 1) == Values{BRIGHTER, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "A lock that begins while the input dims stops it, once", "[dimming-lock]")
{
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    startDimming(device);

    device.setContact(channel, true);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS + MARGIN_MS);
    REQUIRE(commands(device, channel) == Values{BRIGHTER});

    lock(device, channel, LOCKED);
    CHECK(commands(device, channel) == Values{BRIGHTER, STOP});
    lock(device, channel, LOCKED);
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(commands(device, channel) == Values{BRIGHTER, STOP});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "A key that is held when the lock ends acts after it is pressed again",
                 "[dimming-lock]")
{
    const uint8_t channel = GENERATE(0, 1);
    const unsigned heldMs = GENERATE(as<unsigned>{}, SHORT_KEYPRESS_MS, 2 * LONG_KEYPRESS_MS);
    In2Device device;
    startDimming(device);

    // The key is pressed before the lock, the lock begins and ends while it is held
    device.setContact(channel, true);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    lock(device, channel, LOCKED);
    device.advance(heldMs);
    lock(device, channel, RELEASED);
    device.advance(2 * LONG_KEYPRESS_MS);
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);

    holdKey(device, channel, SHORT_KEYPRESS_MS);
    CHECK(switched(device, channel) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "A key that is pressed while locked does nothing after the lock ends",
                 "[dimming-lock]")
{
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    startDimming(device);

    lock(device, channel, LOCKED);
    device.setContact(channel, true);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    lock(device, channel, RELEASED);
    device.advance(2 * LONG_KEYPRESS_MS);
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A locked input with the lock octet 255 sends nothing, and acts again",
                 "[dimming-lock]")
{
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    startDimming(device, false);

    lock(device, channel, LOCKED);
    holdKey(device, channel, SHORT_KEYPRESS_MS);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);

    lock(device, channel, RELEASED);
    CHECK(device.sentCount() == 0);
    holdKey(device, channel, SHORT_KEYPRESS_MS);
    CHECK(switched(device, channel) == Values{1});
}
