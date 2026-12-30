/*
 *  test_switch_pair.cpp - The function "Switch" of two inputs as a pair.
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
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr uint8_t MAIN_TYPE_SWITCH = 0;
    constexpr uint8_t SUB_TYPE_PAIR_FIRST = 25;
    constexpr uint8_t SUB_TYPE_PAIR_SECOND = 26;
    constexpr uint8_t SUB_TYPE_SINGLE_EDGE = 29;
    constexpr uint8_t MAIN_TYPE_DIMMING = 1;
    constexpr uint8_t CODE_OFF = 0;
    constexpr uint8_t CODE_ON = 1;
    constexpr uint8_t CODE_NONE = 255;
    constexpr uint8_t CODE_OTHER = 3; //!< no code of any action: 2 toggles and 255 sends nothing in "short and long"
    constexpr uint8_t TYPE_VALUE_1_BIT = 14; //!< a type of "send values", not of "Switch"
    constexpr uint8_t TRIGGER_OPENING_OCTET = 0;
    constexpr uint8_t TRIGGER_CLOSING_OCTET = 1;
    constexpr uint8_t TRIGGER_NOT_KNOWN = 2; //!< "closing and opening"
    constexpr uint16_t TIME_PAIR_ADDITIONAL = 0x8001;
    constexpr uint16_t TIME_ADDITIONAL = 0x8000;
    constexpr uint16_t TIME_BASIC = 0;           //!< the basic setting of the time of the long keypress, 0.5 s
    constexpr uint16_t TIME_ONE_SECOND = 1;

    using Values = std::vector<unsigned>;

    /// The objects of a pair: 0, 2 and the lock object 5 of the first channel; those of the second channel do not exist
    std::vector<GroupObjectSetup> pairObjects()
    {
        return {groupObject(channelObject(0, OBJECT_SWITCH), FLAGS_COMM_TRANS),
                groupObject(channelObject(0, OBJECT_ADDITIONAL), FLAGS_COMM_TRANS),
                groupObject(channelObject(0, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE)};
    }

    /// The octets the ETS writes for "Switch" as a pair: what the first and the second input send
    ParameterImage switchPair(const Trigger when, const uint8_t firstCode, const uint8_t secondCode)
    {
        ParameterImage image;
        image.setWord(ParameterOffset::STARTUP_DELAY, 0);
        image.setChannelOctet(0, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
        image.setChannelOctet(1, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
        image.setChannelOctet(0, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_FIRST);
        image.setChannelOctet(1, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_SECOND);
        image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_OPENING_OCTET);
        if (when == Trigger::Closing)
        {
            image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_CLOSING_OCTET);
        }
        image.setChannelOctet(0, ChannelOffset::VALUE_TYPE, firstCode);
        image.setChannelOctet(0, ChannelOffset::SECOND_VALUE_TYPE, secondCode);
        return image;
    }

    void startPair(In2Device& device, const ParameterImage& image)
    {
        device.download(image, pairObjects());
        device.powerUp();
    }

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(0, OBJECT_LOCK)), value);
    }

    struct Codes
    {
        uint8_t first;
        uint8_t second;
    };
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Switch pair: Every input of a pair sends its own code as the value", "[switch-pair]")
{
    const Codes codes = GENERATE(Codes{CODE_OFF, CODE_ON}, Codes{CODE_ON, CODE_OFF}, Codes{CODE_ON, CODE_ON},
                                 Codes{CODE_OFF, CODE_OFF});
    ParameterImage image = switchPair(Trigger::Closing, codes.first, codes.second);
    In2Device device;
    startPair(device, image);

    device.moveContact(0, true);
    CHECK(device.written(OBJECT_SWITCH) == Values{codes.first});
    device.moveContact(1, true);
    CHECK(device.written(OBJECT_SWITCH) == Values{codes.first, codes.second});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: The contact change of the first channel counts for both inputs",
                 "[switch-pair]")
{
    const Trigger when = GENERATE(Trigger::Closing, Trigger::Opening);
    ParameterImage image = switchPair(when, CODE_ON, CODE_OFF);
    // The second channel names the other contact change: it does not count
    image.setChannelOctet(1, ChannelOffset::TRIGGER, TRIGGER_CLOSING_OCTET);
    if (when == Trigger::Closing)
    {
        image.setChannelOctet(1, ChannelOffset::TRIGGER, TRIGGER_OPENING_OCTET);
    }
    In2Device device;
    startPair(device, image);
    device.moveContact(0, when == Trigger::Opening);
    device.moveContact(1, when == Trigger::Opening);
    device.clearSent();

    device.moveContact(0, when == Trigger::Closing);
    CHECK(device.written(OBJECT_SWITCH) == Values{CODE_ON});
    device.moveContact(1, when == Trigger::Closing);
    CHECK(device.written(OBJECT_SWITCH) == Values{CODE_ON, CODE_OFF});
    device.moveContact(0, when == Trigger::Opening);
    device.moveContact(1, when == Trigger::Opening);
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: The additional object sends the value of the other octet for each input",
                 "[switch-pair]")
{
    const uint16_t time = GENERATE(TIME_PAIR_ADDITIONAL, TIME_ADDITIONAL);
    const Codes additional = GENERATE(Codes{CODE_OFF, CODE_ON}, Codes{CODE_ON, CODE_OFF});
    ParameterImage image = switchPair(Trigger::Closing, CODE_ON, CODE_ON);
    image.setChannelWord(0, ChannelOffset::TIME, time);
    image.setChannelOctet(0, ChannelOffset::ADDITIONAL_TYPE, additional.first);
    image.setChannelOctet(0, ChannelOffset::SECOND_ADDITIONAL_TYPE, additional.second);
    In2Device device;
    startPair(device, image);

    device.moveContact(0, true);
    CHECK(device.written(OBJECT_ADDITIONAL) == Values{additional.first});
    device.moveContact(1, true);
    CHECK(device.written(OBJECT_ADDITIONAL) == Values{additional.first, additional.second});
    CHECK(device.written(OBJECT_SWITCH) == Values{CODE_ON, CODE_ON});
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: The additional object sends nothing for the code 255", "[switch-pair]")
{
    ParameterImage image = switchPair(Trigger::Closing, CODE_ON, CODE_OFF);
    image.setChannelWord(0, ChannelOffset::TIME, TIME_PAIR_ADDITIONAL);
    image.setChannelOctet(0, ChannelOffset::ADDITIONAL_TYPE, CODE_NONE);
    image.setChannelOctet(0, ChannelOffset::SECOND_ADDITIONAL_TYPE, CODE_OTHER);
    In2Device device;
    startPair(device, image);

    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.written(OBJECT_SWITCH) == Values{CODE_ON, CODE_OFF});
    CHECK(device.written(OBJECT_ADDITIONAL).empty());
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: Another time belongs to the group control, only object 0 sends at once",
                 "[switch-pair]")
{
    const uint16_t time = GENERATE(TIME_BASIC, TIME_ONE_SECOND);
    ParameterImage image = switchPair(Trigger::Closing, CODE_ON, CODE_OFF);
    image.setChannelWord(0, ChannelOffset::TIME, time);
    image.setChannelOctet(0, ChannelOffset::ADDITIONAL_TYPE, CODE_ON);
    image.setChannelOctet(0, ChannelOffset::SECOND_ADDITIONAL_TYPE, CODE_ON);
    In2Device device;
    startPair(device, image);

    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.written(OBJECT_SWITCH) == Values{CODE_ON, CODE_OFF});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: An incomplete pair is silent in both channels", "[switch-pair]")
{
    struct IncompletePair
    {
        uint8_t channel;
        uint32_t offset;
        uint8_t value;
    };
    const IncompletePair incomplete = GENERATE(
            IncompletePair{1, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_FIRST},  // two first inputs
            IncompletePair{0, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_SECOND}, // two second inputs
            IncompletePair{1, ChannelOffset::SUB_TYPE, SUB_TYPE_SINGLE_EDGE}, // the second channel is no pair input
            IncompletePair{1, ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING},   // the second channel is another function
            IncompletePair{0, ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING});  // the first channel is another function
    ParameterImage image = switchPair(Trigger::Closing, CODE_ON, CODE_OFF);
    image.setChannelOctet(incomplete.channel, incomplete.offset, incomplete.value);
    In2Device device;
    startPair(device, image);

    device.moveContact(0, true);
    device.moveContact(1, true);
    device.moveContact(0, false);
    device.moveContact(1, false);
    CHECK(device.written(OBJECT_SWITCH).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: The second input first and the first input second is no pair",
                 "[switch-pair]")
{
    ParameterImage image = switchPair(Trigger::Closing, CODE_ON, CODE_OFF);
    image.setChannelOctet(0, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_SECOND);
    image.setChannelOctet(1, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_FIRST);
    In2Device device;
    startPair(device, image);

    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: A pair with a code that is no value of Switch stays silent",
                 "[switch-pair]")
{
    const Codes codes = GENERATE(Codes{CODE_OTHER, CODE_ON}, Codes{CODE_ON, CODE_OTHER});
    ParameterImage image = switchPair(Trigger::Closing, codes.first, codes.second);
    In2Device device;
    startPair(device, image);

    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.written(OBJECT_SWITCH).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: A code of Switch next to a type of a value is the pair of Send values",
                 "[switch-pair]")
{
    ParameterImage image = switchPair(Trigger::Closing, TYPE_VALUE_1_BIT, CODE_ON);
    image.setChannelOctet(0, ChannelOffset::VALUE, 1);
    In2Device device;
    startPair(device, image);

    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.written(OBJECT_SWITCH) == Values{1}); // only the input with the type of a value sends
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: A pair with the contact change closing and opening stays silent",
                 "[switch-pair]")
{
    ParameterImage image = switchPair(Trigger::Closing, CODE_ON, CODE_OFF);
    image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_NOT_KNOWN);
    In2Device device;
    startPair(device, image);

    device.moveContact(0, true);
    device.moveContact(1, true);
    device.moveContact(0, false);
    device.moveContact(1, false);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: The lock object of the first channel stops both inputs of a pair",
                 "[switch-pair]")
{
    ParameterImage image = switchPair(Trigger::Closing, CODE_ON, CODE_OFF);
    image.setChannelWord(0, ChannelOffset::TIME, TIME_PAIR_ADDITIONAL);
    image.setChannelOctet(0, ChannelOffset::ADDITIONAL_TYPE, CODE_ON);
    image.setChannelOctet(0, ChannelOffset::SECOND_ADDITIONAL_TYPE, CODE_ON);
    In2Device device;
    startPair(device, image);

    lock(device, LOCKED);
    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.sentCount() == 0);
    device.moveContact(0, false);
    device.moveContact(1, false);

    lock(device, RELEASED);
    device.moveContact(0, true);
    CHECK(device.written(OBJECT_SWITCH) == Values{CODE_ON});
    device.moveContact(1, true);
    CHECK(device.written(OBJECT_SWITCH) == Values{CODE_ON, CODE_OFF});
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: A contact of a pair that is closed at the start sends nothing",
                 "[switch-pair]")
{
    ParameterImage image = switchPair(Trigger::Closing, CODE_ON, CODE_OFF);
    In2Device device;
    device.download(image, pairObjects());
    device.setContact(0, true);
    device.setContact(1, true);
    device.powerUp();

    device.advance(DEFAULT_DEBOUNCE_TIME_MS * 2);
    CHECK(device.sentCount() == 0);
    device.moveContact(0, false);
    device.moveContact(0, true);
    CHECK(device.written(OBJECT_SWITCH) == Values{CODE_ON});
}

TEST_CASE_METHOD(In2TestFixture, "Switch pair: A pair of Switch does not disturb a channel with another function",
                 "[switch-pair]")
{
    // A new download with another function replaces the pair
    ParameterImage image = switchPair(Trigger::Closing, CODE_ON, CODE_OFF);
    In2Device device;
    startPair(device, image);
    device.moveContact(0, true);
    CHECK(device.written(OBJECT_SWITCH) == Values{CODE_ON});

    ParameterImage other;
    other.setSwitch(0, Trigger::Closing, false);
    other.setSwitch(1, Trigger::Closing, true);
    other.setWord(ParameterOffset::STARTUP_DELAY, 0);
    std::vector<GroupObjectSetup> objects;
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        objects.push_back(groupObject(channelObject(channel, OBJECT_SWITCH), FLAGS_COMM_TRANS));
    }
    device.download(other, objects);
    device.powerUp();
    device.moveContact(0, false);
    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{0});
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == Values{1});
}
