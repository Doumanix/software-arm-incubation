/*
 *  test_values_pair.cpp - The function "Values" of two inputs as a pair.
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
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr unsigned MARGIN_MS = 4;                 //!< the application runs in steps of 1 ms
    constexpr uint16_t TIME_PAIR_ADDITIONAL = 0x8001; //!< the time octets the ETS writes for the additional object
    constexpr uint16_t TIME_ADDITIONAL = 0x8000;
    constexpr uint16_t TIME_OTHER = 0x0001;
    constexpr uint8_t TYPE_GROUP_CONTROL = 4; //!< what the octet of the additional type holds for the group control
    constexpr uint8_t TYPE_NONE = 255;
    constexpr uint8_t TRIGGER_OPENING_OCTET = 0;
    constexpr uint8_t TRIGGER_CLOSING_OCTET = 1;
    constexpr uint8_t TRIGGER_NOT_KNOWN = 2; //!< "closing and opening" has a setting of its own

    using Telegrams = std::vector<std::vector<uint8_t>>;

    /// The objects of a pair: 0, 2 and the lock object 5 of the first channel; the objects of the second channel
    /// do not exist
    std::vector<GroupObjectSetup> pairObjects(const uint8_t objectType, const uint8_t additionalType)
    {
        return {groupObject(OBJECT_VALUE, FLAGS_COMM_TRANS, objectType),
                groupObject(OBJECT_ADDITIONAL, FLAGS_COMM_TRANS, additionalType),
                groupObject(OBJECT_LOCK, FLAGS_WRITE_COMM_TRANS_UPDATE)};
    }

    /// The device with the image loaded, started without a start-up delay with the contacts open
    void startPair(In2Device& device, ParameterImage& image, const std::vector<GroupObjectSetup>& objects)
    {
        image.setWord(ParameterOffset::STARTUP_DELAY, 0);
        device.download(image, objects);
        device.powerUp();
    }

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(0, OBJECT_LOCK)), value);
    }

    const ValueSetup FIRST_OCTET = {ValueType::ONE_OCTET, {SOME_OCTET}};
    const ValueSetup SECOND_OCTET = {ValueType::ONE_OCTET, {OTHER_OCTET}};
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Every input of a pair sends its own value of every type", "[values-pair]")
{
    const ValueCase valueCase = GENERATE(from_range(valueCases()));
    ParameterImage image;
    image.setValuePair(Trigger::Closing, valueCase.setup, valueCase.other);
    In2Device device;
    startPair(device, image, pairObjects(valueCase.objectType, BIT_1));

    device.moveContact(0, true);
    CHECK(device.writtenData(OBJECT_VALUE) == Telegrams{valueCase.setup.octets});
    device.moveContact(1, true);
    CHECK(device.writtenData(OBJECT_VALUE) == Telegrams{valueCase.setup.octets, valueCase.other.octets});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "The contact change of the first channel counts for both inputs", "[values-pair]")
{
    const Trigger when = GENERATE(Trigger::Closing, Trigger::Opening);
    ParameterImage image;
    image.setValuePair(when, FIRST_OCTET, SECOND_OCTET);
    // The second channel names the other contact change: it does not count
    if (when == Trigger::Closing)
    {
        image.setChannelOctet(1, ChannelOffset::TRIGGER, TRIGGER_OPENING_OCTET);
    }
    else
    {
        image.setChannelOctet(1, ChannelOffset::TRIGGER, TRIGGER_CLOSING_OCTET);
    }
    In2Device device;
    startPair(device, image, pairObjects(BYTE_1, BIT_1));

    device.moveContact(0, true);
    device.moveContact(1, true);
    if (when == Trigger::Closing)
    {
        CHECK(device.writtenData(OBJECT_VALUE) == Telegrams{{SOME_OCTET}, {OTHER_OCTET}});
    }
    else
    {
        CHECK(device.sentCount() == 0);
    }
    device.moveContact(0, false);
    device.moveContact(1, false);
    CHECK(device.writtenData(OBJECT_VALUE) == Telegrams{{SOME_OCTET}, {OTHER_OCTET}});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "The additional object sends a value of every input with a type of its own",
                 "[values-pair]")
{
    const ValueCase additional = GENERATE(from_range(valueCases()));
    const uint16_t time = GENERATE(as<uint16_t>{}, TIME_PAIR_ADDITIONAL, TIME_ADDITIONAL);
    ParameterImage image;
    image.setValuePair(Trigger::Closing, FIRST_OCTET, SECOND_OCTET);
    image.setValuePairAdditional(time, additional.setup, additional.other);
    In2Device device;
    startPair(device, image, pairObjects(BYTE_1, additional.objectType));

    device.moveContact(0, true);
    CHECK(device.writtenData(OBJECT_VALUE) == Telegrams{{SOME_OCTET}});
    CHECK(device.writtenData(OBJECT_ADDITIONAL) == Telegrams{additional.setup.octets});
    device.moveContact(1, true);
    CHECK(device.writtenData(OBJECT_VALUE) == Telegrams{{SOME_OCTET}, {OTHER_OCTET}});
    CHECK(device.writtenData(OBJECT_ADDITIONAL) == Telegrams{additional.setup.octets, additional.other.octets});
    CHECK(device.sentCount() == 4);
}

TEST_CASE_METHOD(In2TestFixture, "The additional object of a pair sends only with the time of the additional object",
                 "[values-pair]")
{
    const uint16_t time = GENERATE(as<uint16_t>{}, 0, TIME_OTHER);
    ParameterImage image;
    image.setValuePair(Trigger::Closing, FIRST_OCTET, SECOND_OCTET);
    image.setValuePairAdditional(time, FIRST_OCTET, SECOND_OCTET);
    In2Device device;
    startPair(device, image, pairObjects(BYTE_1, BYTE_1));

    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.writtenData(OBJECT_VALUE) == Telegrams{{SOME_OCTET}, {OTHER_OCTET}});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "An input of a pair sends its additional value only with a type of a value",
                 "[values-pair]")
{
    const uint8_t type = GENERATE(as<uint8_t>{}, TYPE_GROUP_CONTROL, TYPE_NONE);
    ParameterImage image;
    image.setValuePair(Trigger::Closing, FIRST_OCTET, SECOND_OCTET);
    image.setValuePairAdditional(TIME_PAIR_ADDITIONAL, {type, {SOME_OCTET}}, SECOND_OCTET);
    In2Device device;
    startPair(device, image, pairObjects(BYTE_1, BYTE_1));

    device.moveContact(0, true);
    CHECK(device.sentCount() == 1); // the additional value of the first input has no type
    device.moveContact(1, true);
    CHECK(device.writtenData(OBJECT_ADDITIONAL) == Telegrams{{OTHER_OCTET}});
    CHECK(device.sentCount() == 3);
}

TEST_CASE_METHOD(In2TestFixture, "An input without a type for its value stays silent and the other one sends",
                 "[values-pair]")
{
    const uint8_t silentInput = GENERATE(0, 1);
    ParameterImage image;
    image.setValuePair(Trigger::Closing, FIRST_OCTET, SECOND_OCTET);
    image.setChannelOctet(0, ChannelOffset::VALUE_TYPE + silentInput, TYPE_NONE);
    In2Device device;
    startPair(device, image, pairObjects(BYTE_1, BIT_1));

    device.moveContact(0, true);
    device.moveContact(1, true);
    if (silentInput == 0)
    {
        CHECK(device.writtenData(OBJECT_VALUE) == Telegrams{{OTHER_OCTET}});
    }
    else
    {
        CHECK(device.writtenData(OBJECT_VALUE) == Telegrams{{SOME_OCTET}});
    }
}

namespace
{
    constexpr uint8_t SUB_TYPE_PAIR_FIRST = 25;
    constexpr uint8_t SUB_TYPE_PAIR_SECOND = 26;
    constexpr uint8_t SUB_TYPE_NOT_PAIR = 0;
    constexpr uint8_t MAIN_TYPE_DIMMING = 1;

    /// An octet of a channel that makes the pair incomplete
    struct IncompletePair
    {
        uint8_t channel;
        uint32_t offset;
        uint8_t value;
    };
} // namespace

TEST_CASE_METHOD(In2TestFixture, "An incomplete pair is silent in both channels", "[values-pair]")
{
    const IncompletePair incomplete = GENERATE(
            IncompletePair{1, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_FIRST},  // two first inputs
            IncompletePair{0, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_SECOND}, // two second inputs
            IncompletePair{1, ChannelOffset::SUB_TYPE, SUB_TYPE_NOT_PAIR},   // the second channel is no input of a pair
            IncompletePair{1, ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING},  // the second channel has another function
            IncompletePair{0, ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING}); // the first channel has another function
    ParameterImage image;
    image.setValuePair(Trigger::Closing, FIRST_OCTET, SECOND_OCTET);
    image.setChannelOctet(incomplete.channel, incomplete.offset, incomplete.value);
    In2Device device;
    startPair(device, image, pairObjects(BYTE_1, BYTE_1));

    device.moveContact(0, true);
    device.moveContact(1, true);
    device.moveContact(0, false);
    device.moveContact(1, false);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "The second input in the first channel and the first input in the second is no pair",
                 "[values-pair]")
{
    ParameterImage image;
    image.setValuePair(Trigger::Closing, FIRST_OCTET, SECOND_OCTET);
    image.setChannelOctet(0, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_SECOND);
    image.setChannelOctet(1, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_FIRST);
    In2Device device;
    startPair(device, image, pairObjects(BYTE_1, BYTE_1));

    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Switching as a pair is not known and stays silent", "[values-pair]")
{
    // The types 0 and 1 of the settings 25 and 26 are the pair of the function "Switch"
    constexpr uint8_t TYPE_SWITCH_OFF = 0;
    constexpr uint8_t TYPE_SWITCH_ON = 1;
    ParameterImage image;
    image.setValuePair(Trigger::Closing, {TYPE_SWITCH_OFF, {0}}, {TYPE_SWITCH_ON, {1}});
    In2Device device;
    startPair(device, image, pairObjects(BIT_1, BIT_1));

    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A pair with the contact change closing and opening stays silent", "[values-pair]")
{
    ParameterImage image;
    image.setValuePair(Trigger::Closing, FIRST_OCTET, SECOND_OCTET);
    image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_NOT_KNOWN);
    In2Device device;
    startPair(device, image, pairObjects(BYTE_1, BYTE_1));

    device.moveContact(0, true);
    device.moveContact(1, true);
    device.moveContact(0, false);
    device.moveContact(1, false);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A value of a pair and an object of another size send nothing", "[values-pair]")
{
    const SizeMismatch mismatch = GENERATE(from_range(sizeMismatches()));
    ParameterImage image;
    image.setValuePair(Trigger::Closing, mismatch.setup, mismatch.setup);
    image.setValuePairAdditional(TIME_PAIR_ADDITIONAL, mismatch.setup, mismatch.setup);
    In2Device device;
    startPair(device, image, pairObjects(mismatch.objectType, mismatch.objectType));

    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "The lock object of the first channel stops both inputs of a pair", "[values-pair]")
{
    ParameterImage image;
    image.setValuePair(Trigger::Closing, FIRST_OCTET, SECOND_OCTET);
    image.setValuePairAdditional(TIME_PAIR_ADDITIONAL, FIRST_OCTET, SECOND_OCTET);
    In2Device device;
    startPair(device, image, pairObjects(BYTE_1, BYTE_1));

    lock(device, LOCKED);
    device.moveContact(0, true);
    device.moveContact(1, true);
    device.moveContact(0, false);
    device.moveContact(1, false);
    CHECK(device.sentCount() == 0);

    lock(device, RELEASED);
    device.advance(MARGIN_MS);
    CHECK(device.sentCount() == 0); // nothing is sent when the lock ends
    device.moveContact(1, true);
    CHECK(device.writtenData(OBJECT_VALUE) == Telegrams{{OTHER_OCTET}});
    CHECK(device.writtenData(OBJECT_ADDITIONAL) == Telegrams{{OTHER_OCTET}});
}
TEST_CASE_METHOD(In2TestFixture, "An input of a pair without a type for its value sends no additional value either",
                 "[values-pair]")
{
    ParameterImage image;
    image.setValuePair(Trigger::Closing, FIRST_OCTET, SECOND_OCTET);
    image.setValuePairAdditional(TIME_PAIR_ADDITIONAL, FIRST_OCTET, SECOND_OCTET);
    image.setChannelOctet(0, ChannelOffset::VALUE_TYPE, TYPE_NONE);
    In2Device device;
    startPair(device, image, pairObjects(BYTE_1, BYTE_1));

    device.moveContact(0, true);
    CHECK(device.sentCount() == 0);
    device.moveContact(1, true);
    CHECK(device.writtenData(OBJECT_VALUE) == Telegrams{{OTHER_OCTET}});
    CHECK(device.writtenData(OBJECT_ADDITIONAL) == Telegrams{{OTHER_OCTET}});
}

TEST_CASE_METHOD(In2TestFixture, "The lock object of the first channel works when its own input has no type",
                 "[values-pair]")
{
    ParameterImage image;
    image.setValuePair(Trigger::Closing, FIRST_OCTET, SECOND_OCTET);
    image.setChannelOctet(0, ChannelOffset::VALUE_TYPE, TYPE_NONE);
    In2Device device;
    startPair(device, image, pairObjects(BYTE_1, BYTE_1));

    lock(device, LOCKED);
    device.moveContact(1, true);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A contact of a pair that is closed at the start sends nothing", "[values-pair]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setValuePair(Trigger::Closing, FIRST_OCTET, SECOND_OCTET);
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    In2Device device;
    device.download(image, pairObjects(BYTE_1, BYTE_1));
    device.setContact(channel, true);
    device.powerUp();

    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}
