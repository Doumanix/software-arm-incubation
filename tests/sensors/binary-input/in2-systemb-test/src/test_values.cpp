/*
 *  test_values.cpp - The function "Values" of one input: send a value when the contact changes.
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
    constexpr unsigned MARGIN_MS = 4;
    constexpr uint16_t TIME_ADDITIONAL = 0x8000;    //!< the time octets of a channel with an additional object
    constexpr uint16_t TIME_GROUP_CONTROL = 0x8001; //!< any other time belongs to the group control
    constexpr uint16_t TIME_ONE_SECOND = 1;
    constexpr uint8_t TYPE_GROUP_CONTROL = 4; //!< what the octet of the additional type holds for the group control
    constexpr uint8_t TYPE_NONE = 255;

    using Telegrams = std::vector<std::vector<uint8_t>>;

    /// The objects 0, 2 and 5 of both channels, sized for @p objectType and @p additionalType
    std::vector<GroupObjectSetup> valueObjects(const uint8_t objectType, const uint8_t additionalType)
    {
        std::vector<GroupObjectSetup> objects;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            objects.push_back(groupObject(channelObject(channel, OBJECT_VALUE), FLAGS_COMM_TRANS, objectType));
            objects.push_back(groupObject(channelObject(channel, OBJECT_ADDITIONAL), FLAGS_COMM_TRANS, additionalType));
            objects.push_back(groupObject(channelObject(channel, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
        }
        return objects;
    }

    /// The device with the image loaded, started without a start-up delay with the contacts open
    void startValues(In2Device& device, ParameterImage& image, const std::vector<GroupObjectSetup>& objects)
    {
        image.setWord(ParameterOffset::STARTUP_DELAY, 0);
        device.download(image, objects);
        device.powerUp();
    }

    void lock(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_LOCK)), value);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Every type of value goes on the bus as the octets of its field", "[values]")
{
    const ValueCase valueCase = GENERATE(from_range(valueCases()));
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setValues(channel, ValueEdges::Closing, valueCase.setup);
    In2Device device;
    startValues(device, image, valueObjects(valueCase.objectType, BIT_1));

    device.moveContact(channel, true);
    CHECK(device.writtenData(channelObject(channel, OBJECT_VALUE)) == Telegrams{valueCase.setup.octets});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "A value is sent when the contact closes, opens or changes", "[values]")
{
    const ValueEdges edges = GENERATE(ValueEdges::Closing, ValueEdges::Opening, ValueEdges::Both);
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setValues(channel, edges, {ValueType::ONE_OCTET, {SOME_OCTET}});
    In2Device device;
    startValues(device, image, valueObjects(BYTE_1, BIT_1));

    device.moveContact(channel, true);
    const size_t afterClosing = device.sentCount();
    device.moveContact(channel, false);
    const size_t afterOpening = device.sentCount();
    if (edges == ValueEdges::Closing)
    {
        CHECK(afterClosing == 1);
        CHECK(afterOpening == 1);
    }
    else if (edges == ValueEdges::Opening)
    {
        CHECK(afterClosing == 0);
        CHECK(afterOpening == 1);
    }
    else
    {
        CHECK(afterClosing == 1);
        CHECK(afterOpening == 2);
    }
}

TEST_CASE_METHOD(In2TestFixture, "The additional object sends a value with a type of its own", "[values]")
{
    const ValueCase additional = GENERATE(from_range(valueCases()));
    ParameterImage image;
    image.setValues(0, ValueEdges::Closing, {ValueType::TWO_OCTETS_FLOAT, {SOME_OCTET, OTHER_OCTET}});
    image.setAdditionalValue(0, additional.setup, TIME_ADDITIONAL);
    In2Device device;
    startValues(device, image, valueObjects(BYTE_2, additional.objectType));

    device.moveContact(0, true);
    CHECK(device.writtenData(channelObject(0, OBJECT_VALUE)) == Telegrams{{SOME_OCTET, OTHER_OCTET}});
    CHECK(device.writtenData(channelObject(0, OBJECT_ADDITIONAL)) == Telegrams{additional.setup.octets});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "The additional object sends only with the time of the additional object", "[values]")
{
    const uint16_t time = GENERATE(as<uint16_t>{}, 0, TIME_ONE_SECOND, TIME_GROUP_CONTROL);
    ParameterImage image;
    image.setValues(0, ValueEdges::Closing, {ValueType::ONE_OCTET, {SOME_OCTET}});
    image.setAdditionalValue(0, {ValueType::ONE_OCTET, {OTHER_OCTET}}, time);
    In2Device device;
    startValues(device, image, valueObjects(BYTE_1, BYTE_1));

    device.moveContact(0, true);
    CHECK(device.writtenData(channelObject(0, OBJECT_VALUE)) == Telegrams{{SOME_OCTET}});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "The group control and unknown types of the additional object send nothing there",
                 "[values]")
{
    const uint8_t additionalType = GENERATE(as<uint8_t>{}, TYPE_GROUP_CONTROL, TYPE_NONE, 0, 1, 2, 17, 21);
    ParameterImage image;
    image.setValues(1, ValueEdges::Closing, {ValueType::ONE_OCTET, {SOME_OCTET}});
    image.setAdditionalValue(1, {additionalType, {OTHER_OCTET}}, TIME_ADDITIONAL);
    In2Device device;
    startValues(device, image, valueObjects(BYTE_1, BYTE_1));

    device.moveContact(1, true);
    CHECK(device.writtenData(channelObject(1, OBJECT_VALUE)) == Telegrams{{SOME_OCTET}});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture,
                 "A value reads only as many octets as its type and sends only to an object of that size", "[values]")
{
    const SizeMismatch mismatch = GENERATE(from_range(sizeMismatches()));
    ParameterImage image;
    image.setValues(0, ValueEdges::Closing, mismatch.setup);
    image.setAdditionalValue(0, mismatch.setup, TIME_ADDITIONAL);
    In2Device device;
    startValues(device, image, valueObjects(mismatch.objectType, mismatch.objectType));

    device.moveContact(0, true);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A locked input sends no value until it is released", "[values]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setValues(channel, ValueEdges::Both, {ValueType::ONE_OCTET, {SOME_OCTET}});
    image.setAdditionalValue(channel, {ValueType::ONE_OCTET, {OTHER_OCTET}}, TIME_ADDITIONAL);
    In2Device device;
    startValues(device, image, valueObjects(BYTE_1, BYTE_1));

    lock(device, channel, LOCKED);
    device.moveContact(channel, true);
    device.moveContact(channel, false);
    CHECK(device.sentCount() == 0);

    lock(device, channel, RELEASED);
    device.advance(MARGIN_MS);
    CHECK(device.sentCount() == 0); // nothing is sent when the lock ends
    device.moveContact(channel, true);
    CHECK(device.writtenData(channelObject(channel, OBJECT_VALUE)) == Telegrams{{SOME_OCTET}});
    CHECK(device.writtenData(channelObject(channel, OBJECT_ADDITIONAL)) == Telegrams{{OTHER_OCTET}});
}

TEST_CASE_METHOD(In2TestFixture, "A values input whose contact is closed at the start sends nothing", "[values]")
{
    ParameterImage image;
    image.setValues(0, ValueEdges::Both, {ValueType::ONE_OCTET, {SOME_OCTET}});
    In2Device device;
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    device.download(image, valueObjects(BYTE_1, BIT_1));
    device.setContact(0, true);
    device.powerUp();

    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
    device.moveContact(0, false); // the first change counts
    CHECK(device.writtenData(channelObject(0, OBJECT_VALUE)) == Telegrams{{SOME_OCTET}});
}

TEST_CASE_METHOD(In2TestFixture, "Other functions and unknown settings of the channel stay silent", "[values]")
{
    const ValueSilence silence = GENERATE(from_range(valueSilences()));
    ParameterImage image;
    image.setValues(0, ValueEdges::Closing, {ValueType::ONE_OCTET, {SOME_OCTET}});
    image.setChannelOctet(0, silence.offset, silence.value);
    In2Device device;
    startValues(device, image, valueObjects(BYTE_1, BYTE_1));

    device.moveContact(0, true);
    device.moveContact(0, false);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A values input and another function of the other channel work together", "[values]")
{
    ParameterImage image;
    image.setValues(0, ValueEdges::Closing, {ValueType::ONE_OCTET, {SOME_OCTET}});
    image.setSwitch(1, Trigger::Closing, true);
    In2Device device;
    startValues(device, image, valueObjects(BYTE_1, BYTE_1));

    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.writtenData(channelObject(0, OBJECT_VALUE)) == Telegrams{{SOME_OCTET}});
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == std::vector<unsigned>{1});
}

TEST_CASE_METHOD(In2TestFixture, "A new download changes a values input to another function", "[values]")
{
    ParameterImage valuesImage;
    valuesImage.setValues(0, ValueEdges::Closing, {ValueType::ONE_OCTET, {SOME_OCTET}});
    ParameterImage switchImage;
    switchImage.setSwitch(0, Trigger::Closing, true);
    In2Device device;
    startValues(device, valuesImage, valueObjects(BYTE_1, BYTE_1));
    device.moveContact(0, true);
    REQUIRE(device.writtenData(channelObject(0, OBJECT_VALUE)) == Telegrams{{SOME_OCTET}});

    device.stopApplication(); // the download
    switchImage.setWord(ParameterOffset::STARTUP_DELAY, 0);
    device.download(switchImage, valueObjects(BIT_1, BIT_1));
    device.setContact(0, false);
    device.powerUp();
    device.moveContact(0, true);
    CHECK(device.written(channelObject(0, OBJECT_VALUE)) == std::vector<unsigned>{1});
    CHECK(device.sentCount() == 1);
}
