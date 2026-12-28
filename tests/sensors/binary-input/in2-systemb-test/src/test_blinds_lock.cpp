/*
 *  test_blinds_lock.cpp - The function "Blinds/Shutter" of one input that alternates its direction: the lock object.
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
    constexpr uint8_t LOCK_OCTET_ETS = 255; //!< what the ETS loads for blinds

    constexpr unsigned UP = 0;
    constexpr unsigned DOWN = 1;

    using Values = std::vector<unsigned>;

    Values moves(const In2Device& device, const uint8_t channel)
    {
        return device.written(channelObject(channel, OBJECT_BLIND_MOVE));
    }

    Values steps(const In2Device& device, const uint8_t channel)
    {
        return device.written(channelObject(channel, OBJECT_BLIND_STEP));
    }

    void lock(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_LOCK)), value);
    }

    /// Both inputs are set to @p subType, the octet of the lock action is @p lockOctet
    void startBlinds(In2Device& device, const uint8_t subType, const uint8_t lockOctet = LOCK_OCTET_ETS)
    {
        ParameterImage image;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            image.setBlinds(channel, subType);
            image.setChannelOctet(channel, ChannelOffset::LOCK, lockOctet);
        }
        device.download(image, singleBlindObjects());
        device.startUp();
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Blinds: A locked input sends nothing until it is released", "[blinds-lock]")
{
    const uint8_t channel = GENERATE(0, 1);
    const uint8_t subType = GENERATE(BlindSubType::ALTERNATING_SHORT_STEP, BlindSubType::ALTERNATING_SHORT_MOVE);
    const uint8_t lockOctet = GENERATE(as<uint8_t>{}, LOCK_OCTET_ETS, 0);
    In2Device device;
    startBlinds(device, subType, lockOctet);

    lock(device, channel, LOCKED);
    device.holdKey(channel, SHORT_KEYPRESS_MS);
    device.holdKey(channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);

    lock(device, channel, RELEASED);
    CHECK(device.sentCount() == 0);
    device.holdKey(channel, SHORT_KEYPRESS_MS);
    device.holdKey(channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(moves(device, channel).size() == 1);
    CHECK(steps(device, channel).size() == 1);
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: The lock of one input does not lock the other", "[blinds-lock]")
{
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_MOVE);

    lock(device, 0, LOCKED);
    device.holdKey(1, SHORT_KEYPRESS_MS);
    CHECK(moves(device, 1) == Values{DOWN});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: A lock that begins during a move does not stop it", "[blinds-lock]")
{
    const uint8_t channel = GENERATE(0, 1);
    const uint8_t subType = GENERATE(BlindSubType::ALTERNATING_SHORT_STEP, BlindSubType::ALTERNATING_SHORT_MOVE);
    In2Device device;
    startBlinds(device, subType);

    device.setContact(channel, true);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS + MARGIN_MS);
    CHECK(device.sentCount() == 1);

    lock(device, channel, LOCKED);
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 1); // no stop
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: A lock that begins before the long keypress ends takes the keypress away",
                 "[blinds-lock]")
{
    const uint8_t channel = GENERATE(0, 1);
    const unsigned heldMs = GENERATE(as<unsigned>{}, SHORT_KEYPRESS_MS, 2 * LONG_KEYPRESS_MS);
    const uint8_t subType = GENERATE(BlindSubType::ALTERNATING_SHORT_STEP, BlindSubType::ALTERNATING_SHORT_MOVE);
    In2Device device;
    startBlinds(device, subType);

    device.setContact(channel, true);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    lock(device, channel, LOCKED);
    device.advance(heldMs);
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: A key that is held when the lock ends acts after it is pressed again",
                 "[blinds-lock]")
{
    const uint8_t channel = GENERATE(0, 1);
    const unsigned heldMs = GENERATE(as<unsigned>{}, SHORT_KEYPRESS_MS, 2 * LONG_KEYPRESS_MS);
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_MOVE);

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

    device.holdKey(channel, SHORT_KEYPRESS_MS);
    CHECK(moves(device, channel) == Values{DOWN});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: A key that is pressed while locked does nothing after the lock ends",
                 "[blinds-lock]")
{
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_STEP);

    lock(device, channel, LOCKED);
    device.setContact(channel, true);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    lock(device, channel, RELEASED);
    device.advance(2 * LONG_KEYPRESS_MS);
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: The state of the direction survives a lock", "[blinds-lock]")
{
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_MOVE);

    device.holdKey(0, SHORT_KEYPRESS_MS);
    lock(device, 0, LOCKED);
    device.holdKey(0, SHORT_KEYPRESS_MS);
    lock(device, 0, RELEASED);
    device.holdKey(0, SHORT_KEYPRESS_MS);
    CHECK(moves(device, 0) == Values{DOWN, UP});
}
