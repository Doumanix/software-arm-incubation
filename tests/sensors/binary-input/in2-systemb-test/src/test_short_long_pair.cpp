/*
 *  test_short_long_pair.cpp - "Switch/Send values short/long" of two inputs as a pair.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"
#include "value_cases.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned LONG_MS = 100;                           //!< the time for the long keypress
    constexpr uint16_t LONG_TIME = MILLISECONDS_FLAG | LONG_MS; //!< as the ETS writes it
    constexpr unsigned SHORT_MS = LONG_MS / 2;
    constexpr unsigned MARGIN_MS = 4;
    constexpr uint16_t TIME_AS_LOADED_BY_ETS = 0x0000; //!< the ETS offers no time without a long action
    constexpr uint16_t TIME_60_S = 0x003C;             //!< 60 seconds
    constexpr unsigned SHORT_HELD_MS = 400;
    constexpr unsigned BASIC_TIME_MS = 500; //!< the basic time for the long keypress
    constexpr unsigned TEN_SECONDS_MS = 10000;
    constexpr unsigned OVER_A_MINUTE_MS = 61000;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr uint8_t READ_STATUS_AT_START = 0x02; //!< bit 6 of the octet at offset 2004
    constexpr uint8_t MAIN_TYPE_DIMMING = 1;

    using Values = std::vector<unsigned>;
    using Telegrams = std::vector<std::vector<uint8_t>>;

    const ActionSetup ACTION_NONE = {ActionCode::NONE, {}};
    const ActionSetup ACTION_ON = {ActionCode::ON, {}};
    const ActionSetup ACTION_OFF = {ActionCode::OFF, {}};
    const ActionSetup ACTION_TOGGLE = {ActionCode::TOGGLE, {}};
    const ActionSetup VALUE_A = {ValueType::ONE_OCTET, {SOME_OCTET}};
    const ActionSetup VALUE_B = {ValueType::ONE_OCTET, {OTHER_OCTET}};

    /// The objects 0 to 3 and 5 of the first channel, which the inputs of a pair use
    std::vector<GroupObjectSetup> pairObjects(const uint8_t shortType = BIT_1, const uint8_t longType = BIT_1)
    {
        return {groupObject(OBJECT_SWITCH, FLAGS_COMM_TRANS, shortType),
                groupObject(OBJECT_STATUS, FLAGS_WRITE_COMM_TRANS_UPDATE),
                groupObject(OBJECT_LONG, FLAGS_COMM_TRANS, longType),
                groupObject(OBJECT_LONG_STATUS, FLAGS_WRITE_COMM_TRANS_UPDATE),
                groupObject(OBJECT_LOCK, FLAGS_WRITE_COMM_TRANS_UPDATE)};
    }

    /// The pair with the settings of @p subTypes (first and second input) and the actions given
    ParameterImage pairImage(const uint8_t firstSubType, const uint8_t secondSubType, const ActionSetup& firstShort,
                             const ActionSetup& secondShort, const ActionSetup& firstLong,
                             const ActionSetup& secondLong)
    {
        ParameterImage image;
        image.setShortLongPair({firstSubType, secondSubType, Trigger::Closing, firstShort, secondShort, firstLong,
                                secondLong, LONG_TIME});
        return image;
    }

    /// The settings of a pair that sends the short keypress when the key is released or at once
    struct PairSubTypes
    {
        uint8_t first;
        uint8_t second;
    };

    const PairSubTypes RELEASED_PAIR = {ShortLongSubType::PAIR_RELEASED_FIRST, ShortLongSubType::PAIR_RELEASED_SECOND};
    const PairSubTypes PRESSED_PAIR = {ShortLongSubType::PAIR_PRESSED_FIRST, ShortLongSubType::PAIR_PRESSED_SECOND};

    /// The device with the image loaded; it starts at once, without the start-up delay, to save simulated time
    void startDevice(In2Device& device, const ParameterImage& image, const std::vector<GroupObjectSetup>& objects)
    {
        ParameterImage withoutDelay = image;
        withoutDelay.setWord(ParameterOffset::STARTUP_DELAY, 0);
        device.download(withoutDelay, objects);
        device.powerUp();
    }

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(OBJECT_LOCK), value);
    }

    Values shortSent(const In2Device& device)
    {
        return device.written(OBJECT_SWITCH);
    }

    Values longSent(const In2Device& device)
    {
        return device.written(OBJECT_LONG);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Short long pair: Each input sends its own short and long value", "[short-long-pair]")
{
    const PairSubTypes subTypes = GENERATE(RELEASED_PAIR, PRESSED_PAIR);
    const uint8_t key = GENERATE(0, 1);
    const ActionSetup shortOctets[] = {{ValueType::ONE_OCTET, {SOME_OCTET}}, {ValueType::ONE_OCTET, {OTHER_OCTET}}};
    const ActionSetup longValues[] = {{ValueType::TWO_OCTETS_FLOAT, {0x0C, 0x1A}},
                                      {ValueType::TWO_OCTETS_UNSIGNED, {0xAB, 0xCD}}};
    In2Device device;
    startDevice(
            device,
            pairImage(subTypes.first, subTypes.second, shortOctets[0], shortOctets[1], longValues[0], longValues[1]),
            pairObjects(BYTE_1, BYTE_2));

    device.holdKey(key, SHORT_MS);
    CHECK(device.writtenData(OBJECT_SWITCH) == Telegrams{shortOctets[key].octets});
    device.clearSent();
    device.holdKey(key, LONG_MS + SHORT_MS);
    CHECK(device.writtenData(OBJECT_LONG) == Telegrams{longValues[key].octets});
    size_t expectedTelegrams = 1;
    if (subTypes.first == PRESSED_PAIR.first)
    {
        expectedTelegrams = 2; // the short value at once and the long value in addition
    }
    CHECK(device.sentCount() == expectedTelegrams);
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: Switching OFF and ON for the short and the long keypress",
                 "[short-long-pair]")
{
    In2Device device;
    startDevice(device,
                pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, ACTION_ON, ACTION_OFF, ACTION_OFF, ACTION_ON),
                pairObjects());

    device.holdKey(0, SHORT_MS);
    device.holdKey(1, SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    device.holdKey(1, LONG_MS + SHORT_MS);
    CHECK(shortSent(device) == Values{1, 0});
    CHECK(longSent(device) == Values{0, 1});
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: Both inputs toggle the same states", "[short-long-pair]")
{
    In2Device device;
    startDevice(device,
                pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, ACTION_TOGGLE, ACTION_TOGGLE, ACTION_TOGGLE,
                          ACTION_TOGGLE),
                pairObjects());

    device.holdKey(0, SHORT_MS);
    device.holdKey(1, SHORT_MS);
    device.holdKey(0, SHORT_MS);
    device.holdKey(1, LONG_MS + SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(shortSent(device) == Values{1, 0, 1});
    CHECK(longSent(device) == Values{1, 0});
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: The status objects of the first channel set the toggled states",
                 "[short-long-pair]")
{
    In2Device device;
    startDevice(device,
                pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, ACTION_TOGGLE, ACTION_TOGGLE, ACTION_TOGGLE,
                          ACTION_TOGGLE),
                pairObjects());

    device.receiveWrite(objectAddress(OBJECT_STATUS), 1);
    device.receiveWrite(objectAddress(OBJECT_LONG_STATUS), 1);
    device.holdKey(1, SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(shortSent(device) == Values{0});
    CHECK(longSent(device) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: The first input requests the status of toggling once at the start",
                 "[short-long-pair]")
{
    ParameterImage image = pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, ACTION_TOGGLE, ACTION_TOGGLE,
                                     ACTION_TOGGLE, ACTION_ON);
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    In2Device device;
    device.download(image, pairObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * 1000);

    CHECK(device.sentCount(objectAddress(OBJECT_STATUS), APCI_GROUP_VALUE_READ_PDU) == 1);
    CHECK(device.sentCount(objectAddress(OBJECT_LONG_STATUS), APCI_GROUP_VALUE_READ_PDU) == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: An input without a long action does not send long",
                 "[short-long-pair]")
{
    const PairSubTypes subTypes = GENERATE(RELEASED_PAIR, PRESSED_PAIR);
    const uint8_t silent = GENERATE(0, 1);
    ActionSetup longActions[] = {ACTION_ON, ACTION_ON};
    longActions[silent] = ACTION_NONE;
    In2Device device;
    startDevice(device, pairImage(subTypes.first, subTypes.second, VALUE_A, VALUE_B, longActions[0], longActions[1]),
                pairObjects(BYTE_1));

    device.holdKey(silent, LONG_MS + SHORT_MS);
    CHECK(longSent(device).empty());
    device.holdKey(1 - silent, LONG_MS + SHORT_MS);
    CHECK(longSent(device) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: An input without a long action next to one with it sends nothing",
                 "[short-long-pair]")
{
    const uint8_t silent = GENERATE(0, 1);
    ActionSetup longActions[] = {ACTION_ON, ACTION_ON};
    longActions[silent] = ACTION_NONE;
    In2Device device;
    startDevice(device,
                pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, VALUE_A, VALUE_B, longActions[0], longActions[1]),
                pairObjects(BYTE_1));

    device.holdKey(silent, SHORT_MS);
    CHECK(shortSent(device).size() == 1);
    device.clearSent();
    device.holdKey(silent, LONG_MS + SHORT_MS); // too long, and there is no long action: nothing
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: Without a long action in both inputs the release sends short",
                 "[short-long-pair]")
{
    const uint8_t key = GENERATE(0, 1);
    const uint16_t time = GENERATE(TIME_AS_LOADED_BY_ETS, TIME_60_S);
    const unsigned heldMs = GENERATE(SHORT_HELD_MS, BASIC_TIME_MS, TEN_SECONDS_MS, OVER_A_MINUTE_MS);
    ParameterImage image =
            pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, VALUE_A, VALUE_B, ACTION_NONE, ACTION_NONE);
    image.setChannelWord(0, ChannelOffset::TIME, time);
    image.setChannelWord(1, ChannelOffset::TIME, time);
    In2Device device;
    startDevice(device, image, pairObjects(BYTE_1));

    device.setContact(key, true);
    device.advance(heldMs);
    CHECK(device.sentCount() == 0); // nothing while the key is held
    device.setContact(key, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    uint8_t expected = SOME_OCTET;
    if (key == 1)
    {
        expected = OTHER_OCTET;
    }
    CHECK(device.writtenData(OBJECT_SWITCH) == Telegrams{{expected}});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: Both keys without a long action held together send at the release",
                 "[short-long-pair]")
{
    In2Device device;
    startDevice(device,
                pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, ACTION_ON, ACTION_OFF, ACTION_NONE, ACTION_NONE),
                pairObjects());

    device.setContact(0, true);
    device.advance(SHORT_MS);
    device.setContact(1, true);
    device.advance(10 * LONG_MS);
    CHECK(device.sentCount() == 0);
    device.setContact(1, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(shortSent(device) == Values{0});
    device.setContact(0, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(shortSent(device) == Values{0, 1});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: A lock while the key is held stops the short keypress without long",
                 "[short-long-pair]")
{
    const uint8_t key = GENERATE(0, 1);
    In2Device device;
    startDevice(device,
                pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, ACTION_ON, ACTION_ON, ACTION_NONE, ACTION_NONE),
                pairObjects());

    device.setContact(key, true);
    device.advance(LONG_MS + SHORT_MS);
    lock(device, LOCKED);
    lock(device, RELEASED);
    device.setContact(key, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);

    device.holdKey(key, 10 * LONG_MS); // the next long keypress sends again
    CHECK(shortSent(device) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: Both keys held together run their own time", "[short-long-pair]")
{
    constexpr unsigned OFFSET_MS = 60;
    In2Device device;
    startDevice(device,
                pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, ACTION_ON, ACTION_ON, ACTION_ON, ACTION_OFF),
                pairObjects());

    device.setContact(0, true);
    device.advance(OFFSET_MS);
    device.setContact(1, true);
    // the time of the first key is over, the one of the second key is not
    device.advance(LONG_MS + MARGIN_MS - OFFSET_MS + DEFAULT_DEBOUNCE_TIME_MS);
    CHECK(longSent(device) == Values{1});
    device.advance(OFFSET_MS);
    CHECK(longSent(device) == Values{1, 0});
    device.setContact(0, false);
    device.setContact(1, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: Both orders of the keys and a key of the pair alone",
                 "[short-long-pair]")
{
    const bool secondFirst = GENERATE(false, true);
    In2Device device;
    startDevice(device, pairImage(PRESSED_PAIR.first, PRESSED_PAIR.second, VALUE_A, VALUE_B, ACTION_OFF, ACTION_ON),
                pairObjects(BYTE_1));

    device.holdKey(secondFirst, SHORT_MS);
    device.holdKey(!secondFirst, SHORT_MS);
    if (secondFirst)
    {
        CHECK(device.writtenData(OBJECT_SWITCH) == Telegrams{{OTHER_OCTET}, {SOME_OCTET}});
    }
    else
    {
        CHECK(device.writtenData(OBJECT_SWITCH) == Telegrams{{SOME_OCTET}, {OTHER_OCTET}});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: An incomplete pair is silent in both channels", "[short-long-pair]")
{
    struct IncompletePair
    {
        uint8_t firstSubType;
        uint8_t secondSubType;
    };
    const IncompletePair incomplete = GENERATE(
            IncompletePair{ShortLongSubType::PAIR_RELEASED_FIRST, ShortLongSubType::PAIR_PRESSED_SECOND},  // 23 with 26
            IncompletePair{ShortLongSubType::PAIR_PRESSED_FIRST, ShortLongSubType::PAIR_RELEASED_SECOND},  // 25 with 24
            IncompletePair{ShortLongSubType::PAIR_PRESSED_FIRST, ShortLongSubType::PAIR_PRESSED_FIRST},    // 25 and 25
            IncompletePair{ShortLongSubType::PAIR_RELEASED_SECOND, ShortLongSubType::PAIR_RELEASED_FIRST}, // 24 and 23
            IncompletePair{ShortLongSubType::PAIR_PRESSED_FIRST, ShortLongSubType::PRESSED});              // 25 alone
    In2Device device;
    startDevice(
            device,
            pairImage(incomplete.firstSubType, incomplete.secondSubType, ACTION_ON, ACTION_ON, ACTION_ON, ACTION_ON),
            pairObjects());

    device.holdKey(0, LONG_MS + SHORT_MS);
    device.holdKey(1, LONG_MS + SHORT_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: A pair with another function in a channel is silent",
                 "[short-long-pair]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image =
            pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, ACTION_ON, ACTION_ON, ACTION_ON, ACTION_ON);
    image.setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING);
    In2Device device;
    startDevice(device, image, pairObjects());

    device.holdKey(0, SHORT_MS);
    device.holdKey(1, SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    device.holdKey(1, LONG_MS + SHORT_MS);
    CHECK(shortSent(device).empty());
    CHECK(longSent(device).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: The lock of the first channel stops both inputs",
                 "[short-long-pair]")
{
    const PairSubTypes subTypes = GENERATE(RELEASED_PAIR, PRESSED_PAIR);
    In2Device device;
    startDevice(device, pairImage(subTypes.first, subTypes.second, VALUE_A, VALUE_B, ACTION_OFF, ACTION_ON),
                pairObjects(BYTE_1));

    lock(device, LOCKED); // before the keypress
    device.holdKey(0, LONG_MS + SHORT_MS);
    device.holdKey(1, LONG_MS + SHORT_MS);
    CHECK(device.sentCount() == 0);

    lock(device, RELEASED);
    device.setContact(0, true);
    device.setContact(1, true);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + SHORT_MS);
    lock(device, LOCKED); // between the stages: the open long keypress of both keys is dropped
    device.advance(LONG_MS);
    lock(device, RELEASED);
    device.setContact(0, false);
    device.setContact(1, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(longSent(device).empty());

    device.clearSent();
    device.holdKey(1, LONG_MS + SHORT_MS); // after the lock
    CHECK(longSent(device) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: A key that is held at the start does nothing", "[short-long-pair]")
{
    const uint8_t key = GENERATE(0, 1);
    In2Device device;
    device.download(pairImage(PRESSED_PAIR.first, PRESSED_PAIR.second, VALUE_A, VALUE_B, ACTION_OFF, ACTION_ON),
                    pairObjects(BYTE_1));
    device.powerUp();
    device.setContact(key, true);
    device.advance(DEFAULT_STARTUP_DELAY_S * 1000 + LONG_MS);
    device.clearSent();
    device.setContact(key, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: A new download gives the second input its new values",
                 "[short-long-pair]")
{
    In2Device device;
    startDevice(device, pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, VALUE_A, VALUE_A, ACTION_ON, ACTION_ON),
                pairObjects(BYTE_1));
    device.holdKey(1, SHORT_MS);
    REQUIRE(device.writtenData(OBJECT_SWITCH) == Telegrams{{SOME_OCTET}});

    // The channels are read in order: the second input must not keep what the first one had before
    device.stopApplication();
    ParameterImage image = pairImage(PRESSED_PAIR.first, PRESSED_PAIR.second, VALUE_B, VALUE_B, ACTION_OFF, ACTION_OFF);
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    device.download(image, pairObjects(BYTE_1));
    device.powerUp();
    device.holdKey(1, SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(device.writtenData(OBJECT_SWITCH) == Telegrams{{OTHER_OCTET}, {OTHER_OCTET}});
    CHECK(longSent(device) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: A download with an invalid first channel silences the second",
                 "[short-long-pair]")
{
    In2Device device;
    startDevice(device,
                pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, ACTION_ON, ACTION_ON, ACTION_ON, ACTION_ON),
                pairObjects());
    device.holdKey(1, SHORT_MS);
    REQUIRE(shortSent(device) == Values{1});

    device.stopApplication();
    ParameterImage image =
            pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, ACTION_ON, ACTION_ON, ACTION_ON, ACTION_ON);
    image.setChannelOctet(0, ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING);
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    device.download(image, pairObjects());
    device.powerUp();
    device.holdKey(1, LONG_MS + SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(shortSent(device).empty());
    CHECK(longSent(device).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: A pair of values with the group codes belongs to Send values",
                 "[short-long-pair]")
{
    // the settings 25 and 26 with a type of a value and the group codes 255 are "Send values" of a pair
    ParameterImage image;
    image.setValuePair(Trigger::Closing, {ValueType::ONE_OCTET, {SOME_OCTET}}, {ValueType::ONE_OCTET, {OTHER_OCTET}});
    image.setChannelOctet(0, ChannelOffset::ADDITIONAL_TYPE, ActionCode::NONE);
    image.setChannelOctet(0, ChannelOffset::SECOND_ADDITIONAL_TYPE, ActionCode::NONE);
    In2Device device;
    startDevice(device, image, pairObjects(BYTE_1, BYTE_1));

    device.holdKey(0, SHORT_MS);
    device.holdKey(1, SHORT_MS);
    CHECK(device.writtenData(OBJECT_SWITCH) == Telegrams{{SOME_OCTET}, {OTHER_OCTET}});
    CHECK(device.sentCount() == 2);
}

namespace
{
    /// A pair in which only one input toggles in the stage (the ETS writes the code of the other input as 255 or ON)
    ParameterImage onlyOneToggles(const bool longStage, const bool secondToggles)
    {
        ActionSetup shortActions[] = {ACTION_ON, ACTION_OFF};
        ActionSetup longActions[] = {ACTION_ON, ACTION_OFF};
        ActionSetup* stageActions = shortActions;
        if (longStage)
        {
            stageActions = longActions;
        }
        stageActions[0] = ACTION_NONE;
        stageActions[1] = ACTION_NONE;
        stageActions[secondToggles] = ACTION_TOGGLE;
        return pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, shortActions[0], shortActions[1], longActions[0],
                         longActions[1]);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Short long pair: One input that toggles takes the status object of its stage",
                 "[short-long-pair]")
{
    const bool longStage = GENERATE(true, false);
    const bool secondToggles = GENERATE(true, false);
    In2Device device;
    startDevice(device, onlyOneToggles(longStage, secondToggles), pairObjects());

    uint16_t statusObject = OBJECT_STATUS;
    if (longStage)
    {
        statusObject = OBJECT_LONG_STATUS;
    }
    device.receiveWrite(objectAddress(statusObject), 1);
    unsigned heldMs = SHORT_MS;
    if (longStage)
    {
        heldMs = LONG_MS + SHORT_MS;
    }
    device.holdKey(secondToggles, heldMs);
    if (longStage)
    {
        CHECK(longSent(device) == Values{0});
    }
    else
    {
        CHECK(shortSent(device) == Values{0});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: One input that toggles makes the pair ask once for its status",
                 "[short-long-pair]")
{
    const bool longStage = GENERATE(true, false);
    const bool secondToggles = GENERATE(true, false);
    ParameterImage image = onlyOneToggles(longStage, secondToggles);
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    In2Device device;
    device.download(image, pairObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * 1000);

    size_t shortRequests = 1;
    size_t longRequests = 0;
    if (longStage)
    {
        shortRequests = 0;
        longRequests = 1;
    }
    CHECK(device.sentCount(objectAddress(OBJECT_STATUS), APCI_GROUP_VALUE_READ_PDU) == shortRequests);
    CHECK(device.sentCount(objectAddress(OBJECT_LONG_STATUS), APCI_GROUP_VALUE_READ_PDU) == longRequests);
}

TEST_CASE_METHOD(In2TestFixture, "Short long pair: Nobody toggles, nobody asks for a status", "[short-long-pair]")
{
    ParameterImage image = pairImage(RELEASED_PAIR.first, RELEASED_PAIR.second, ACTION_ON, ACTION_OFF, ACTION_NONE,
                                     ACTION_ON);
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    In2Device device;
    device.download(image, pairObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * 1000);

    CHECK(device.sentCount(objectAddress(OBJECT_STATUS), APCI_GROUP_VALUE_READ_PDU) == 0);
    CHECK(device.sentCount(objectAddress(OBJECT_LONG_STATUS), APCI_GROUP_VALUE_READ_PDU) == 0);
}
