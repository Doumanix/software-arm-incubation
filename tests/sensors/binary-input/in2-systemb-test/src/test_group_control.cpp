/*
 *  test_group_control.cpp - The group control of "Switch" and "Send values": the long and the extra long keypress.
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
    constexpr unsigned LONG_MS = 100;       //!< the time of the long keypress
    constexpr unsigned EXTRA_LONG_MS = 250; //!< the time of the extra long keypress
    constexpr unsigned SHORT_MS = LONG_MS / 2;
    constexpr unsigned EARLY_EXTRA_LONG_MS = LONG_MS / 2; //!< a time for the extra long keypress below the long one
    constexpr unsigned MARGIN_MS = 4;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr unsigned BASIC_LONG_KEYPRESS_MS = 500;
    constexpr uint16_t TIME_ADDITIONAL = 0x8000;
    constexpr uint8_t TRIGGER_BOTH_EDGES = 2;
    constexpr uint8_t SUB_TYPE_SWITCH_PAIR_FIRST = 25;
    constexpr uint8_t SUB_TYPE_SWITCH_PAIR_SECOND = 26;
    constexpr uint8_t MAIN_TYPE_SWITCH = 0;
    constexpr uint8_t MAIN_TYPE_DIMMING = 1;
    constexpr uint8_t CODE_GROUP = ActionCode::GROUP_FIRST;

    using Values = std::vector<unsigned>;
    using Telegrams = std::vector<std::vector<uint8_t>>;

    /// The time octets as the ETS writes them: milliseconds
    constexpr uint16_t millisecondsOf(const unsigned milliseconds)
    {
        return static_cast<uint16_t>(MILLISECONDS_FLAG | milliseconds);
    }

    /// The objects 0 to 2, 4 and 5 of the first channel, sized for @p objectType; the object 3 does not exist
    std::vector<GroupObjectSetup> groupObjects(const uint8_t objectType = BIT_1)
    {
        return {groupObject(OBJECT_SWITCH, FLAGS_COMM_TRANS, objectType),
                groupObject(OBJECT_STATUS, FLAGS_WRITE_COMM_TRANS_UPDATE),
                groupObject(OBJECT_LONG, FLAGS_COMM_TRANS, objectType),
                groupObject(OBJECT_EXTRA_LONG, FLAGS_COMM_TRANS, objectType),
                groupObject(OBJECT_LOCK, FLAGS_WRITE_COMM_TRANS_UPDATE)};
    }

    /// The octets of the group control of the channel 0: the codes and the two times (0 for no extra long keypress)
    void setGroup(ParameterImage& image, const uint8_t longCode, const uint8_t extraCode, const unsigned extraMs)
    {
        image.setChannelWord(0, ChannelOffset::TIME, millisecondsOf(LONG_MS));
        image.setChannelOctet(0, ChannelOffset::ADDITIONAL_TYPE, longCode);
        image.setChannelOctet(0, ChannelOffset::EXTRA_LONG_CODE, extraCode);
        uint16_t extraTime = 0;
        if (extraMs != 0)
        {
            extraTime = millisecondsOf(extraMs);
        }
        image.setChannelWord(0, ChannelOffset::EXTRA_LONG_TIME, extraTime);
    }

    /// "Switch" of one input with the group control
    ParameterImage switchImage(const bool value, const unsigned extraMs = EXTRA_LONG_MS)
    {
        ParameterImage image;
        image.setSwitch(0, Trigger::Closing, value);
        setGroup(image, CODE_GROUP, CODE_GROUP, extraMs);
        return image;
    }

    /// "Switch" of two inputs as a pair with the group control: the codes of the long and the extra long keypress
    ParameterImage switchPairImage(const uint8_t firstLong, const uint8_t secondLong, const uint8_t firstExtra,
                                   const uint8_t secondExtra, const unsigned extraMs = EXTRA_LONG_MS)
    {
        ParameterImage image;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            image.setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
        }
        image.setChannelOctet(0, ChannelOffset::SUB_TYPE, SUB_TYPE_SWITCH_PAIR_FIRST);
        image.setChannelOctet(1, ChannelOffset::SUB_TYPE, SUB_TYPE_SWITCH_PAIR_SECOND);
        image.setChannelOctet(0, ChannelOffset::TRIGGER, 1);
        image.setChannelOctet(0, ChannelOffset::VALUE_TYPE, ActionCode::ON);
        image.setChannelOctet(0, ChannelOffset::SECOND_VALUE_TYPE, ActionCode::OFF);
        setGroup(image, firstLong, firstExtra, extraMs);
        image.setChannelOctet(0, ChannelOffset::SECOND_ADDITIONAL_TYPE, secondLong);
        image.setChannelOctet(0, ChannelOffset::SECOND_EXTRA_LONG_CODE, secondExtra);
        return image;
    }

    /// "Send values" of two inputs as a pair with the group control
    ParameterImage valuePairImage(const ValueSetup& first, const ValueSetup& second, const uint8_t firstLong,
                                  const uint8_t secondLong, const uint8_t firstExtra, const uint8_t secondExtra,
                                  const unsigned extraMs = EXTRA_LONG_MS)
    {
        ParameterImage image;
        image.setValuePair(Trigger::Closing, first, second);
        setGroup(image, firstLong, firstExtra, extraMs);
        image.setChannelOctet(0, ChannelOffset::SECOND_ADDITIONAL_TYPE, secondLong);
        image.setChannelOctet(0, ChannelOffset::SECOND_EXTRA_LONG_CODE, secondExtra);
        return image;
    }

    /// The device with the image loaded; it starts at once, without the start-up delay, to save simulated time
    void startDevice(In2Device& device, const ParameterImage& image, const std::vector<GroupObjectSetup>& objects)
    {
        ParameterImage withoutDelay = image;
        withoutDelay.setWord(ParameterOffset::STARTUP_DELAY, 0);
        device.download(withoutDelay, objects);
        device.powerUp();
    }

    /// The objects the telegrams were sent on, in the order they were sent
    std::vector<uint16_t> sentOn(const In2Device& device)
    {
        std::vector<uint16_t> objects;
        for (const SentTelegram& telegram: device.sentTelegrams())
        {
            for (const uint16_t object: {OBJECT_SWITCH, OBJECT_LONG, OBJECT_EXTRA_LONG})
            {
                if (telegram.destination == objectAddress(object))
                {
                    objects.push_back(object);
                }
            }
        }
        return objects;
    }

    using Order = std::vector<uint16_t>;

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(OBJECT_LOCK), value);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Group control: A key that is held sends the value on the long and extra long object",
                 "[group]")
{
    const bool value = GENERATE(true, false);
    In2Device device;
    startDevice(device, switchImage(value), groupObjects());

    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG, OBJECT_EXTRA_LONG});
    CHECK(device.written(OBJECT_SWITCH) == Values{value});
    CHECK(device.written(OBJECT_LONG) == Values{value});
    CHECK(device.written(OBJECT_EXTRA_LONG) == Values{value});
}

TEST_CASE_METHOD(In2TestFixture, "Group control: Toggling sends the value that it toggled to", "[group]")
{
    ParameterImage image;
    image.setToggle(0, Trigger::Closing);
    setGroup(image, CODE_GROUP, CODE_GROUP, EXTRA_LONG_MS);
    In2Device device;
    startDevice(device, image, groupObjects());

    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(device.written(OBJECT_SWITCH) == Values{1, 0});
    CHECK(device.written(OBJECT_LONG) == Values{1, 0});
    CHECK(device.written(OBJECT_EXTRA_LONG) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "Group control: Every type of a value goes on the long and the extra long object",
                 "[group]")
{
    const ValueCase valueCase = GENERATE(from_range(valueCases()));
    ParameterImage image;
    image.setValues(0, ValueEdges::Closing, valueCase.setup);
    setGroup(image, CODE_GROUP, CODE_GROUP, EXTRA_LONG_MS);
    In2Device device;
    startDevice(device, image, groupObjects(valueCase.objectType));

    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG, OBJECT_EXTRA_LONG});
    CHECK(device.writtenData(OBJECT_LONG) == Telegrams{valueCase.setup.octets});
    CHECK(device.writtenData(OBJECT_EXTRA_LONG) == Telegrams{valueCase.setup.octets});
}

TEST_CASE_METHOD(In2TestFixture, "Group control: Both times count from the keypress", "[group]")
{
    In2Device device;
    startDevice(device, switchImage(true), groupObjects());

    device.setContact(0, true);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + LONG_MS - MARGIN_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH});
    device.advance(2 * MARGIN_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG});
    device.advance(EXTRA_LONG_MS - LONG_MS - 2 * MARGIN_MS); // 250 ms after the keypress, not after the long keypress
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG});
    device.advance(2 * MARGIN_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG, OBJECT_EXTRA_LONG});
    device.advance(EXTRA_LONG_MS);
    device.setContact(0, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(sentOn(device).size() == 3); // each stage once, the release sends nothing
}

TEST_CASE_METHOD(In2TestFixture, "Group control: The long keypress comes at its millisecond", "[group]")
{
    const unsigned heldMs = GENERATE(LONG_MS - 1, LONG_MS, LONG_MS + 1);
    In2Device device;
    startDevice(device, switchImage(true, 0), groupObjects());

    device.holdKey(0, heldMs);
    if (heldMs >= LONG_MS)
    {
        CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG});
    }
    else
    {
        CHECK(sentOn(device) == Order{OBJECT_SWITCH});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Group control: Releasing the key between the stages drops the later one", "[group]")
{
    In2Device device;
    startDevice(device, switchImage(true), groupObjects());

    device.holdKey(0, SHORT_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH});
    device.holdKey(0, LONG_MS + SHORT_MS);
    device.advance(EXTRA_LONG_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_SWITCH, OBJECT_LONG});
    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS); // the next keypress begins again
    CHECK(sentOn(device).size() == 6);
}

TEST_CASE_METHOD(In2TestFixture, "Group control: Without an extra long time or action only the long keypress comes",
                 "[group]")
{
    struct NoExtra
    {
        uint8_t extraCode;
        unsigned extraMs;
    };
    const NoExtra noExtra = GENERATE(NoExtra{CODE_GROUP, 0}, NoExtra{ActionCode::NONE, EXTRA_LONG_MS},
                                     NoExtra{ActionCode::OFF, EXTRA_LONG_MS});
    ParameterImage image = switchImage(true);
    setGroup(image, CODE_GROUP, noExtra.extraCode, noExtra.extraMs);
    In2Device device;
    startDevice(device, image, groupObjects());

    device.holdKey(0, EXTRA_LONG_MS + LONG_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG});
}

TEST_CASE_METHOD(In2TestFixture, "Group control: Without the long keypress there is no extra long one", "[group]")
{
    const uint8_t longCode = GENERATE(as<uint8_t>{}, ActionCode::NONE, ActionCode::OFF, ActionCode::ON);
    ParameterImage image = switchImage(true);
    setGroup(image, longCode, CODE_GROUP, EXTRA_LONG_MS);
    In2Device device;
    startDevice(device, image, groupObjects());

    device.holdKey(0, EXTRA_LONG_MS + LONG_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH});
}

TEST_CASE_METHOD(In2TestFixture, "Group control: An extra long time not above the long one comes at its own time",
                 "[group]")
{
    const unsigned extraMs = GENERATE(as<unsigned>{}, LONG_MS, EARLY_EXTRA_LONG_MS);
    In2Device device;
    startDevice(device, switchImage(true, extraMs), groupObjects());

    device.holdKey(0, LONG_MS + SHORT_MS);
    if (extraMs == LONG_MS)
    {
        CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG, OBJECT_EXTRA_LONG}); // one pass: long first
    }
    else
    {
        CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_EXTRA_LONG, OBJECT_LONG});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Group control: The time of the long keypress 0 is the basic setting", "[group]")
{
    ParameterImage image = switchImage(true, 0);
    image.setChannelWord(0, ChannelOffset::TIME, 0);
    image.setWord(ParameterOffset::LONG_KEYPRESS_BASIC, millisecondsOf(BASIC_LONG_KEYPRESS_MS));
    In2Device device;
    startDevice(device, image, groupObjects());

    device.holdKey(0, BASIC_LONG_KEYPRESS_MS - SHORT_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH});
    device.holdKey(0, BASIC_LONG_KEYPRESS_MS + SHORT_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_SWITCH, OBJECT_LONG});
}

TEST_CASE_METHOD(In2TestFixture, "Group control: The time octets of the additional object are no group control",
                 "[group]")
{
    ParameterImage image = switchImage(true);
    image.setChannelWord(0, ChannelOffset::TIME, TIME_ADDITIONAL);
    In2Device device;
    startDevice(device, image, groupObjects());

    device.moveContact(0, true);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG}); // the additional object sends with the keypress
    device.advance(EXTRA_LONG_MS + LONG_MS);
    device.moveContact(0, false);
    CHECK(sentOn(device).size() == 2); // there is no long and no extra long keypress
}

TEST_CASE_METHOD(In2TestFixture, "Group control: A contact change that is no trigger stays silent", "[group]")
{
    ParameterImage image = switchImage(true);
    image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_BOTH_EDGES);
    In2Device device;
    startDevice(device, image, groupObjects());

    device.holdKey(0, EXTRA_LONG_MS + LONG_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Group control: A value goes only on an object of its type", "[group]")
{
    ParameterImage image;
    image.setValues(0, ValueEdges::Closing, {ValueType::ONE_OCTET, {SOME_OCTET}});
    setGroup(image, CODE_GROUP, CODE_GROUP, EXTRA_LONG_MS);
    In2Device device;
    startDevice(device, image,
                {groupObject(OBJECT_SWITCH, FLAGS_COMM_TRANS, BYTE_1),
                 groupObject(OBJECT_LONG, FLAGS_COMM_TRANS, BYTE_2),
                 groupObject(OBJECT_EXTRA_LONG, FLAGS_COMM_TRANS, BIT_1)});

    device.holdKey(0, EXTRA_LONG_MS + LONG_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH});
}

TEST_CASE_METHOD(In2TestFixture, "Group control: A key that is held at the start does nothing", "[group]")
{
    In2Device device;
    device.download(switchImage(true), groupObjects());
    device.powerUp();
    device.advance(SHORT_MS);
    device.setContact(0, true);
    device.advance(DEFAULT_STARTUP_DELAY_S * 1000 + EXTRA_LONG_MS);
    device.clearSent();
    device.advance(EXTRA_LONG_MS);
    device.setContact(0, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Group control: A locked input sends nothing before, between and after the stages",
                 "[group]")
{
    In2Device device;
    startDevice(device, switchImage(true), groupObjects());

    lock(device, LOCKED); // before the keypress
    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    CHECK(device.sentCount() == 0);
    lock(device, RELEASED);

    device.setContact(0, true); // between the stages: the keypress counts as released and the open stages drop
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + LONG_MS + SHORT_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG});
    lock(device, LOCKED);
    device.advance(EXTRA_LONG_MS);
    lock(device, RELEASED); // the key is still held: it acts after it is pressed again
    device.advance(EXTRA_LONG_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG});
    device.setContact(0, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);

    device.clearSent();
    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS); // after the lock
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG, OBJECT_EXTRA_LONG});
}

TEST_CASE_METHOD(In2TestFixture, "Group control: Another channel works on its own function", "[group]")
{
    ParameterImage image = switchImage(true);
    image.setSwitch(1, Trigger::Closing, false);
    In2Device device;
    std::vector<GroupObjectSetup> objects = groupObjects();
    objects.push_back(groupObject(channelObject(1, OBJECT_SWITCH), FLAGS_COMM_TRANS));
    startDevice(device, image, objects);

    device.moveContact(1, true);
    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == Values{0});
    CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG, OBJECT_EXTRA_LONG});
}

TEST_CASE_METHOD(In2TestFixture, "Group control: A new download changes the group control to another function",
                 "[group]")
{
    In2Device device;
    startDevice(device, switchImage(true), groupObjects());
    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    REQUIRE(sentOn(device).size() == 3);

    device.stopApplication();
    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, false);
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    device.download(image, groupObjects());
    device.powerUp();
    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    CHECK(sentOn(device) == Order{OBJECT_SWITCH});
    CHECK(device.written(OBJECT_SWITCH) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "Group control: Octets that are left over send nothing on unlinked objects", "[group]")
{
    // The octets of an input without a group control hold what the ETS wrote before: the objects 2 and 4 do not exist
    struct Rest
    {
        ParameterImage image;
        uint8_t objectType;
    };
    ParameterImage switchRest;
    switchRest.setSwitch(0, Trigger::Closing, true);
    ParameterImage valueRest;
    valueRest.setValues(0, ValueEdges::Closing, {ValueType::ONE_OCTET, {SOME_OCTET}});
    const Rest rest =
            GENERATE_COPY(Rest{switchRest, BIT_1}, Rest{valueRest, BYTE_1}, Rest{switchPairImage(1, 0, 0, 0, 0), BIT_1},
                          Rest{valuePairImage({ValueType::ONE_OCTET, {SOME_OCTET}},
                                              {ValueType::ONE_OCTET, {OTHER_OCTET}}, 1, 0, 0, 0, 0),
                               BYTE_1});
    ParameterImage image = rest.image;
    image.setChannelOctet(0, ChannelOffset::ADDITIONAL_TYPE, ActionCode::ON);
    image.setChannelWord(0, ChannelOffset::TIME, 0);
    image.setChannelOctet(0, ChannelOffset::EXTRA_LONG_CODE, ActionCode::OFF);
    image.setChannelOctet(0, ChannelOffset::SECOND_EXTRA_LONG_CODE, ActionCode::OFF);
    image.setChannelWord(0, ChannelOffset::EXTRA_LONG_TIME, 0);
    In2Device device;
    startDevice(device, image, {groupObject(OBJECT_SWITCH, FLAGS_COMM_TRANS, rest.objectType)});

    device.holdKey(0, 2 * BASIC_LONG_KEYPRESS_MS);
    device.holdKey(1, 2 * BASIC_LONG_KEYPRESS_MS);
    CHECK(device.written(OBJECT_LONG).empty());
    CHECK(device.written(OBJECT_EXTRA_LONG).empty());
    CHECK(device.sentCount() <= 2); // the values of the contact changes only
}

TEST_CASE_METHOD(In2TestFixture, "Group control pair: Switch sends ON, OFF or nothing for each input and stage",
                 "[group-pair]")
{
    struct Codes
    {
        uint8_t first;
        uint8_t second;
    };
    const Codes longCodes = GENERATE(Codes{ActionCode::ON, ActionCode::OFF}, Codes{ActionCode::ON, ActionCode::NONE},
                                     Codes{ActionCode::NONE, ActionCode::OFF}, Codes{ActionCode::OFF, ActionCode::ON});
    const Codes extraCodes = GENERATE(Codes{ActionCode::OFF, ActionCode::ON}, Codes{ActionCode::NONE, ActionCode::ON},
                                      Codes{ActionCode::ON, ActionCode::NONE});
    const uint8_t key = GENERATE(0, 1);
    In2Device device;
    startDevice(device, switchPairImage(longCodes.first, longCodes.second, extraCodes.first, extraCodes.second),
                groupObjects());

    device.holdKey(key, EXTRA_LONG_MS + SHORT_MS);
    Order expected = {OBJECT_SWITCH};
    Values expectedLong;
    Values expectedExtra;
    uint8_t longCode = longCodes.first;
    uint8_t extraCode = extraCodes.first;
    if (key == 1)
    {
        longCode = longCodes.second;
        extraCode = extraCodes.second;
    }
    if (longCode != ActionCode::NONE)
    {
        expected.push_back(OBJECT_LONG);
        expectedLong.push_back(longCode);
    }
    if (extraCode != ActionCode::NONE)
    {
        expected.push_back(OBJECT_EXTRA_LONG);
        expectedExtra.push_back(extraCode);
    }
    CHECK(sentOn(device) == expected);
    CHECK(device.written(OBJECT_LONG) == expectedLong);
    CHECK(device.written(OBJECT_EXTRA_LONG) == expectedExtra);
}

TEST_CASE_METHOD(In2TestFixture, "Group control pair: Send values sends the value of the input named by the code",
                 "[group-pair]")
{
    struct Codes
    {
        uint8_t first;
        uint8_t second;
    };
    const ValueCase valueCase = GENERATE(from_range(valueCases()));
    const Codes codes = GENERATE(Codes{ActionCode::GROUP_FIRST, ActionCode::GROUP_SECOND},
                                 Codes{ActionCode::GROUP_FIRST, ActionCode::NONE},
                                 Codes{ActionCode::NONE, ActionCode::GROUP_SECOND});
    const uint8_t key = GENERATE(0, 1);
    In2Device device;
    startDevice(device,
                valuePairImage(valueCase.setup, valueCase.other, codes.first, codes.second, codes.first, codes.second),
                groupObjects(valueCase.objectType));

    device.holdKey(key, EXTRA_LONG_MS + SHORT_MS);
    uint8_t code = codes.first;
    ValueSetup own = valueCase.setup;
    if (key == 1)
    {
        code = codes.second;
        own = valueCase.other;
    }
    Telegrams expected;
    Order expectedOrder = {OBJECT_SWITCH};
    if (code != ActionCode::NONE)
    {
        expected = {own.octets};
        expectedOrder = {OBJECT_SWITCH, OBJECT_LONG, OBJECT_EXTRA_LONG};
    }
    CHECK(sentOn(device) == expectedOrder);
    CHECK(device.writtenData(OBJECT_LONG) == expected);
    CHECK(device.writtenData(OBJECT_EXTRA_LONG) == expected);
}

TEST_CASE_METHOD(In2TestFixture, "Group control pair: No extra long time, or one that is not above the long one",
                 "[group-pair]")
{
    const unsigned extraMs = GENERATE(as<unsigned>{}, 0, LONG_MS, EARLY_EXTRA_LONG_MS);
    In2Device device;
    startDevice(device, switchPairImage(ActionCode::ON, ActionCode::OFF, ActionCode::ON, ActionCode::OFF, extraMs),
                groupObjects());

    device.holdKey(1, LONG_MS + SHORT_MS);
    if (extraMs == 0)
    {
        CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG});
    }
    else if (extraMs == LONG_MS)
    {
        CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_LONG, OBJECT_EXTRA_LONG});
    }
    else
    {
        CHECK(sentOn(device) == Order{OBJECT_SWITCH, OBJECT_EXTRA_LONG, OBJECT_LONG});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Group control pair: Both keys held together run their own times", "[group-pair]")
{
    constexpr unsigned OFFSET_MS = 60;
    In2Device device;
    startDevice(device, switchPairImage(ActionCode::ON, ActionCode::OFF, ActionCode::ON, ActionCode::OFF),
                groupObjects());

    device.setContact(0, true);
    device.advance(OFFSET_MS);
    device.setContact(1, true);
    // the long time of the first key is over
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + LONG_MS - OFFSET_MS + MARGIN_MS);
    CHECK(device.written(OBJECT_LONG) == Values{1});
    device.advance(OFFSET_MS);
    CHECK(device.written(OBJECT_LONG) == Values{1, 0});
    device.advance(EXTRA_LONG_MS);
    CHECK(device.written(OBJECT_EXTRA_LONG) == Values{1, 0});
    device.setContact(0, false);
    device.setContact(1, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(sentOn(device).size() == 6);
}

TEST_CASE_METHOD(In2TestFixture, "Group control pair: Both orders of the keys send their own values", "[group-pair]")
{
    const bool secondFirst = GENERATE(false, true);
    In2Device device;
    startDevice(device,
                valuePairImage({ValueType::ONE_OCTET, {SOME_OCTET}}, {ValueType::ONE_OCTET, {OTHER_OCTET}},
                               ActionCode::GROUP_FIRST, ActionCode::GROUP_SECOND, ActionCode::NONE, ActionCode::NONE),
                groupObjects(BYTE_1));

    device.holdKey(secondFirst, LONG_MS + SHORT_MS);
    device.holdKey(!secondFirst, LONG_MS + SHORT_MS);
    if (secondFirst)
    {
        CHECK(device.writtenData(OBJECT_LONG) == Telegrams{{OTHER_OCTET}, {SOME_OCTET}});
    }
    else
    {
        CHECK(device.writtenData(OBJECT_LONG) == Telegrams{{SOME_OCTET}, {OTHER_OCTET}});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Group control pair: The lock of the first channel stops both inputs", "[group-pair]")
{
    In2Device device;
    startDevice(device, switchPairImage(ActionCode::ON, ActionCode::OFF, ActionCode::ON, ActionCode::OFF),
                groupObjects());

    lock(device, LOCKED); // before the keypress
    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    device.holdKey(1, EXTRA_LONG_MS + SHORT_MS);
    CHECK(device.sentCount() == 0);
    lock(device, RELEASED);
    device.setContact(0, true); // the keys act in different passes: one value per object in a pass
    device.advance(MARGIN_MS);
    device.setContact(1, true);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + LONG_MS + SHORT_MS);
    CHECK(device.written(OBJECT_LONG) == Values{1, 0});
    lock(device, LOCKED); // between the stages
    device.advance(EXTRA_LONG_MS);
    lock(device, RELEASED);
    device.advance(EXTRA_LONG_MS);
    device.setContact(0, false);
    device.setContact(1, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.written(OBJECT_EXTRA_LONG).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Group control pair: A key that is held at the start does nothing", "[group-pair]")
{
    const uint8_t key = GENERATE(0, 1);
    In2Device device;
    device.download(switchPairImage(ActionCode::ON, ActionCode::OFF, ActionCode::ON, ActionCode::OFF), groupObjects());
    device.powerUp();
    device.setContact(key, true);
    device.advance(DEFAULT_STARTUP_DELAY_S * 1000 + EXTRA_LONG_MS);
    device.clearSent();
    device.advance(EXTRA_LONG_MS);
    device.setContact(key, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Group control pair: A new download gives the second input its new codes",
                 "[group-pair]")
{
    In2Device device;
    startDevice(device, switchPairImage(ActionCode::ON, ActionCode::OFF, ActionCode::NONE, ActionCode::NONE),
                groupObjects());
    device.holdKey(1, LONG_MS + SHORT_MS);
    REQUIRE(device.written(OBJECT_LONG) == Values{0});

    device.stopApplication();
    ParameterImage image = switchPairImage(ActionCode::OFF, ActionCode::ON, ActionCode::NONE, ActionCode::NONE);
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    device.download(image, groupObjects());
    device.powerUp();
    device.holdKey(1, LONG_MS + SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(device.written(OBJECT_LONG) == Values{1, 0});
}

TEST_CASE_METHOD(In2TestFixture, "Group control pair: A download with an invalid first channel silences the second",
                 "[group-pair]")
{
    In2Device device;
    startDevice(device, switchPairImage(ActionCode::ON, ActionCode::OFF, ActionCode::ON, ActionCode::OFF),
                groupObjects());
    device.holdKey(1, LONG_MS + SHORT_MS);
    REQUIRE(device.written(OBJECT_LONG) == Values{0});

    device.stopApplication();
    ParameterImage image = switchPairImage(ActionCode::ON, ActionCode::OFF, ActionCode::ON, ActionCode::OFF);
    image.setChannelOctet(0, ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING);
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    device.download(image, groupObjects());
    device.powerUp();
    device.holdKey(1, EXTRA_LONG_MS + SHORT_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Group control pair: The time octets of the additional object are no group control",
                 "[group-pair]")
{
    const uint16_t time = GENERATE(as<uint16_t>{}, TIME_ADDITIONAL, 0x8001);
    ParameterImage image = switchPairImage(ActionCode::ON, ActionCode::OFF, ActionCode::ON, ActionCode::OFF);
    image.setChannelWord(0, ChannelOffset::TIME, time);
    In2Device device;
    startDevice(device, image, groupObjects());

    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    device.holdKey(1, EXTRA_LONG_MS + SHORT_MS);
    CHECK(sentOn(device).size() == 4); // the value and the additional value of each input
    CHECK(device.written(OBJECT_EXTRA_LONG).empty());
}
