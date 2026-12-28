/*
 *  test_blinds.cpp - The function "Blinds/Shutter" of one input that alternates its direction.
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
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    constexpr unsigned DEBOUNCE_MS = DEFAULT_DEBOUNCE_TIME_MS;
    constexpr unsigned MARGIN_MS = 4;          //!< the application runs in steps of 1 ms
    constexpr unsigned LONG_KEYPRESS_MS = 500; //!< the basic setting of the product, 33268 = 0.5 s
    constexpr unsigned SHORT_KEYPRESS_MS = 100;
    constexpr unsigned COARSE_STEP_MS = 100; //!< for a time of seconds
    constexpr unsigned MILLISECONDS_200 = 200;
    constexpr unsigned SECONDS_2 = 2;
    constexpr unsigned READ_STATUS_AT_START = 0x02;                    //!< bit 6 of the octet at offset 2004

    // The direction on all objects of the function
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

    uint16_t statusAddress(const uint8_t channel)
    {
        return objectAddress(channelObject(channel, OBJECT_BLIND_STATUS));
    }

    void sendStatus(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_BLIND_STATUS)), value);
    }

    /// Both inputs are set to @p subType
    void startBlinds(In2Device& device, const uint8_t subType, ParameterImage image = ParameterImage())
    {
        image.setBlinds(0, subType);
        image.setBlinds(1, subType);
        device.download(image, singleBlindObjects());
        device.startUp();
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Blinds: Short = step, long = move: the keypress sends one telegram when it ends",
                 "[blinds]")
{
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_STEP);

    device.holdKey(channel, SHORT_KEYPRESS_MS); // the state is up: the step goes down
    CHECK(steps(device, channel) == Values{DOWN});
    CHECK(moves(device, channel).empty());
    CHECK(device.sentCount() == 1);

    device.holdKey(channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(moves(device, channel) == Values{DOWN});
    CHECK(steps(device, channel) == Values{DOWN});
    CHECK(device.sentCount() == 2);

    device.holdKey(channel, SHORT_KEYPRESS_MS); // the state is down: the step goes up
    CHECK(steps(device, channel) == Values{DOWN, UP});
    CHECK(device.sentCount() == 3);
    CHECK(moves(device, 1 - channel).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: Short = move, long = step: the keypress sends one telegram when it ends",
                 "[blinds]")
{
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_MOVE);

    device.holdKey(channel, SHORT_KEYPRESS_MS);
    CHECK(moves(device, channel) == Values{DOWN});
    CHECK(steps(device, channel).empty());
    CHECK(device.sentCount() == 1);

    device.holdKey(channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS); // the state is down: the step goes up
    CHECK(moves(device, channel) == Values{DOWN});
    CHECK(steps(device, channel) == Values{UP});
    CHECK(device.sentCount() == 2);

    device.holdKey(channel, SHORT_KEYPRESS_MS);
    CHECK(moves(device, channel) == Values{DOWN, UP});
    CHECK(device.sentCount() == 3);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: A long keypress acts when the time has passed, not when the key is released",
                 "[blinds]")
{
    const uint8_t subType = GENERATE(BlindSubType::ALTERNATING_SHORT_STEP, BlindSubType::ALTERNATING_SHORT_MOVE);
    In2Device device;
    startBlinds(device, subType);

    device.setContact(0, true);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS - MARGIN_MS);
    CHECK(device.sentCount() == 0);
    device.advance(2 * MARGIN_MS);
    CHECK(device.sentCount() == 1);
    device.advance(LONG_KEYPRESS_MS * 3); // nothing is repeated
    device.setContact(0, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: The time for the long keypress ends exactly at its limit", "[blinds]")
{
    const unsigned heldMs = GENERATE(as<unsigned>{}, LONG_KEYPRESS_MS - 1, LONG_KEYPRESS_MS, LONG_KEYPRESS_MS + 1);
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_STEP);

    device.holdKey(0, heldMs);
    CHECK(device.sentCount() == 1);
    if (heldMs < LONG_KEYPRESS_MS)
    {
        CHECK(steps(device, 0) == Values{DOWN});
    }
    else
    {
        CHECK(moves(device, 0) == Values{DOWN});
    }
}

namespace
{
    /// A setting of the time for the long keypress and the time in milliseconds it means
    struct LongKeypressSetting
    {
        uint16_t inputTime; //!< the parameter of the input
        uint16_t basicTime; //!< the basic setting
        unsigned milliseconds;
    };
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Blinds: The time for the long keypress is the input's own or the basic setting",
                 "[blinds]")
{
    // 0 takes the basic setting; bit 15 set is milliseconds in the other bits, bit 15 clear is seconds
    const LongKeypressSetting setting = GENERATE(
            LongKeypressSetting{MILLISECONDS_FLAG | MILLISECONDS_200, DEFAULT_LONG_KEYPRESS_TIME, MILLISECONDS_200},
            LongKeypressSetting{SECONDS_2, DEFAULT_LONG_KEYPRESS_TIME, SECONDS_2 * MILLISECONDS_PER_SECOND},
            LongKeypressSetting{0, DEFAULT_LONG_KEYPRESS_TIME, LONG_KEYPRESS_MS},
            LongKeypressSetting{0, SECONDS_2, SECONDS_2 * MILLISECONDS_PER_SECOND});
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setWord(ParameterOffset::LONG_KEYPRESS_BASIC, setting.basicTime);
    image.setChannelWord(channel, ChannelOffset::TIME, setting.inputTime);
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_STEP, image);

    device.holdKey(channel, setting.milliseconds - MARGIN_MS);
    CHECK(steps(device, channel) == Values{DOWN});
    CHECK(moves(device, channel).empty());

    device.holdKey(channel, setting.milliseconds + MARGIN_MS);
    CHECK(moves(device, channel) == Values{DOWN});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: The first move after the start goes down, then the moves alternate",
                 "[blinds]")
{
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_MOVE);

    for (unsigned press = 0; press < 5; press++)
    {
        device.holdKey(channel, SHORT_KEYPRESS_MS);
    }
    CHECK(moves(device, channel) == Values{DOWN, UP, DOWN, UP, DOWN});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: A step sends the opposite of the state and does not change it", "[blinds]")
{
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_STEP);

    device.holdKey(0, SHORT_KEYPRESS_MS);
    device.holdKey(0, SHORT_KEYPRESS_MS);
    CHECK(steps(device, 0) == Values{DOWN, DOWN}); // before the first move: the slats close

    device.holdKey(0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS); // move down
    device.holdKey(0, SHORT_KEYPRESS_MS);
    device.holdKey(0, SHORT_KEYPRESS_MS);
    CHECK(steps(device, 0) == Values{DOWN, DOWN, UP, UP}); // after a move down: the slats open
    device.holdKey(0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(moves(device, 0) == Values{DOWN, UP}); // the steps did not change the state
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: The status object sets the state: 1 is down, 0 is up", "[blinds]")
{
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_MOVE);

    sendStatus(device, channel, DOWN);
    device.holdKey(channel, SHORT_KEYPRESS_MS);
    sendStatus(device, channel, UP);
    device.holdKey(channel, SHORT_KEYPRESS_MS);
    sendStatus(device, channel, UP);
    device.holdKey(channel, SHORT_KEYPRESS_MS);
    sendStatus(device, channel, DOWN);
    device.holdKey(channel, SHORT_KEYPRESS_MS);
    CHECK(moves(device, channel) == Values{UP, DOWN, DOWN, UP});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: The status object sets the direction of the steps", "[blinds]")
{
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_STEP);

    sendStatus(device, 0, DOWN);
    device.holdKey(0, SHORT_KEYPRESS_MS);
    sendStatus(device, 0, UP);
    device.holdKey(0, SHORT_KEYPRESS_MS);
    CHECK(steps(device, 0) == Values{UP, DOWN});
    CHECK(steps(device, 1).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: The status for toggling is requested at the start if the parameter says so",
                 "[blinds]")
{
    const bool requested = GENERATE(true, false);
    const uint8_t subType = GENERATE(BlindSubType::ALTERNATING_SHORT_STEP, BlindSubType::ALTERNATING_SHORT_MOVE);
    ParameterImage image;
    if (requested)
    {
        image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    }
    image.setBlinds(0, subType);
    image.setBlinds(1, subType);
    In2Device device;
    device.download(image, singleBlindObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);

    unsigned expected = 0;
    if (requested)
    {
        expected = 1;
    }
    CHECK(device.sentCount(statusAddress(0), APCI_GROUP_VALUE_READ_PDU) == expected);
    CHECK(device.sentCount(statusAddress(1), APCI_GROUP_VALUE_READ_PDU) == expected);
    if (expected != 0)
    {
        device.receiveResponse(objectAddress(channelObject(0, OBJECT_BLIND_STATUS)), DOWN);
        device.clearSent();
        device.holdKey(0, SHORT_KEYPRESS_MS);
        CHECK(((moves(device, 0) == Values{UP}) || (steps(device, 0) == Values{UP})));
    }
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: A key that is held at the start does nothing", "[blinds]")
{
    const uint8_t channel = GENERATE(0, 1);
    const unsigned heldMs = GENERATE(as<unsigned>{}, SHORT_KEYPRESS_MS, 2 * LONG_KEYPRESS_MS);
    const uint8_t subType = GENERATE(BlindSubType::ALTERNATING_SHORT_STEP, BlindSubType::ALTERNATING_SHORT_MOVE);
    ParameterImage image;
    image.setBlinds(0, subType);
    image.setBlinds(1, subType);
    In2Device device;
    device.download(image, singleBlindObjects());
    device.setContact(channel, true);
    device.startUp();

    device.advance(heldMs);
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);

    device.holdKey(channel, SHORT_KEYPRESS_MS); // the next keypress counts
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: A key that is pressed during the start-up delay does nothing", "[blinds]")
{
    ParameterImage image;
    image.setBlinds(0, BlindSubType::ALTERNATING_SHORT_MOVE);
    In2Device device;
    device.download(image, singleBlindObjects());
    device.powerUp();
    device.advance(SHORT_KEYPRESS_MS);
    device.setContact(0, true);
    device.advance(DEFAULT_STARTUP_DELAY_S * MILLISECONDS_PER_SECOND);
    device.clearSent();
    device.setContact(0, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: Group control extra long is not supported, the objects 3 and 4 stay silent",
                 "[blinds]")
{
    const unsigned extraLongTime = GENERATE(1, 20);
    ParameterImage image;
    image.setBlinds(0, BlindSubType::ALTERNATING_SHORT_STEP);
    image.setBlinds(1, BlindSubType::ALTERNATING_SHORT_STEP);
    image.setChannelWord(0, ChannelOffset::DELAY_TIME, extraLongTime);
    image.setChannelWord(1, ChannelOffset::DELAY_TIME, extraLongTime);
    In2Device device;
    device.download(image, singleBlindObjects(true));
    device.startUp();

    device.holdKey(0, SHORT_KEYPRESS_MS);
    device.holdKey(0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    device.setContact(1, true);
    device.advance((extraLongTime + 1) * MILLISECONDS_PER_SECOND * 2, COARSE_STEP_MS);
    device.setContact(1, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(steps(device, 0) == Values{DOWN});
    CHECK(moves(device, 0) == Values{DOWN});
    CHECK(moves(device, 1) == Values{DOWN});
    CHECK(device.written(channelObject(0, OBJECT_BLIND_GROUP_MOVE)).empty());
    CHECK(device.written(channelObject(0, OBJECT_BLIND_GROUP_STEP)).empty());
    CHECK(device.written(channelObject(1, OBJECT_BLIND_GROUP_MOVE)).empty());
    CHECK(device.written(channelObject(1, OBJECT_BLIND_GROUP_STEP)).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: A setting that is not known stays silent", "[blinds]")
{
    // 5 and 7 are not settings of the product, 12 and above neither; 4/5, 6/7 and 10/11 are no pairs
    const uint8_t subType = GENERATE(as<uint8_t>{}, 5, 7, 12, 13, 128, 255);
    In2Device device;
    startBlinds(device, subType);

    device.holdKey(0, SHORT_KEYPRESS_MS);
    device.holdKey(0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    device.holdKey(1, SHORT_KEYPRESS_MS);
    device.holdKey(1, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: One input switches or dims, the other one moves blinds", "[blinds]")
{
    const bool dimming = GENERATE(true, false);
    ParameterImage image;
    image.setBlinds(1, BlindSubType::ALTERNATING_SHORT_MOVE);
    std::vector<GroupObjectSetup> objects = singleBlindObjects();
    if (dimming)
    {
        image.setDimming(0, DimInput::Single);
        objects = singleDimmingObjects();
    }
    else
    {
        image.setSwitch(0, Trigger::Closing, true);
    }
    In2Device device;
    device.download(image, objects);
    device.startUp();

    device.holdKey(0, SHORT_KEYPRESS_MS);
    device.holdKey(1, SHORT_KEYPRESS_MS);
    CHECK(moves(device, 1) == Values{DOWN});
    CHECK(device.written(OBJECT_SWITCH) == Values{1}); // the first input switched or toggled
}

TEST_CASE_METHOD(In2TestFixture, "Blinds: A new download with another function changes what the input does", "[blinds]")
{
    In2Device device;
    startBlinds(device, BlindSubType::ALTERNATING_SHORT_MOVE);
    device.holdKey(0, SHORT_KEYPRESS_MS);
    CHECK(moves(device, 0) == Values{DOWN});

    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    image.setBlinds(1, BlindSubType::ALTERNATING_SHORT_STEP);
    device.download(image, singleBlindObjects());
    device.startUp();
    device.holdKey(0, SHORT_KEYPRESS_MS);
    device.holdKey(1, SHORT_KEYPRESS_MS);
    CHECK(device.written(channelObject(0, OBJECT_BLIND_MOVE)) == Values{1});
    CHECK(steps(device, 1) == Values{DOWN}); // the state of the former function is forgotten: up
    CHECK(moves(device, 1).empty());
}
