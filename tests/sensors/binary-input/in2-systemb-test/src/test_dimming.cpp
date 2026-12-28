/*
 *  test_dimming.cpp - The function "Dimming" of one input: short and long keypress, time and direction.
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
    constexpr unsigned HOLD_MS = 3 * MILLISECONDS_PER_SECOND;

    // Values of the relative dimming object with the settings of the product: ETS value 1 and 9
    constexpr unsigned DARKER = 1;
    constexpr unsigned BRIGHTER = 9;
    constexpr unsigned STOP = 0;

    constexpr unsigned READ_STATUS_AT_START = 0x02; //!< bit 6 of the octet at offset 2004

    using Values = std::vector<unsigned>;

    Values commands(const In2Device& device, const uint8_t channel)
    {
        return device.written(channelObject(channel, OBJECT_DIM_COMMAND));
    }

    Values switched(const In2Device& device, const uint8_t channel)
    {
        return device.written(channelObject(channel, OBJECT_SWITCH));
    }

    /// The contact is closed for @p heldMs between the debounced changes, then the debounced opening passes
    void holdKey(In2Device& device, const uint8_t channel, const unsigned heldMs)
    {
        device.setContact(channel, true);
        device.advance(heldMs);
        device.setContact(channel, false);
        device.advance(DEBOUNCE_MS + MARGIN_MS);
    }

    void writeStatus(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_DIM_STATUS)), value);
    }

    /// The device with two inputs that dim on their own, started
    void startDimming(In2Device& device, ParameterImage& image)
    {
        image.setDimming(0, DimInput::Single);
        image.setDimming(1, DimInput::Single);
        device.download(image, singleDimmingObjects());
        device.startUp();
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "A short keypress toggles when the key is released", "[dimming]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    In2Device device;
    startDimming(device, image);

    device.setContact(channel, true);
    device.advance(SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(switched(device, channel) == Values{1});

    holdKey(device, channel, SHORT_KEYPRESS_MS);
    holdKey(device, channel, SHORT_KEYPRESS_MS);
    CHECK(switched(device, channel) == Values{1, 0, 1});
    CHECK(device.sentCount() == 3);
}

TEST_CASE_METHOD(In2TestFixture, "A long keypress sends one dim command and stops when the key is released",
                 "[dimming]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    In2Device device;
    startDimming(device, image);

    device.setContact(channel, true);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS - MARGIN_MS);
    CHECK(device.sentCount() == 0);
    device.advance(2 * MARGIN_MS);
    CHECK(commands(device, channel) == Values{BRIGHTER});

    device.advance(HOLD_MS); // the command is not repeated
    CHECK(commands(device, channel) == Values{BRIGHTER});
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(commands(device, channel) == Values{BRIGHTER, STOP});
    CHECK(device.sentCount() == 2); // nothing on the switch object
}

TEST_CASE_METHOD(In2TestFixture, "The time for the long keypress ends exactly at its limit", "[dimming]")
{
    const unsigned heldMs = GENERATE(as<unsigned>{}, LONG_KEYPRESS_MS - 1, LONG_KEYPRESS_MS, LONG_KEYPRESS_MS + 1);
    ParameterImage image;
    In2Device device;
    startDimming(device, image);

    holdKey(device, 0, heldMs);
    if (heldMs < LONG_KEYPRESS_MS)
    {
        CHECK(switched(device, 0) == Values{1});
        CHECK(commands(device, 0).empty());
    }
    else
    {
        CHECK(switched(device, 0).empty());
        CHECK(commands(device, 0) == Values{BRIGHTER, STOP});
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

    constexpr unsigned SECONDS_2 = 2;
    constexpr unsigned MILLISECONDS_200 = 200;
} // namespace

TEST_CASE_METHOD(In2TestFixture, "The time for the long keypress is the input's own or the basic setting", "[dimming]")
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
    startDimming(device, image);

    holdKey(device, channel, setting.milliseconds - MARGIN_MS); // short: the state becomes ON
    CHECK(switched(device, channel) == Values{1});
    CHECK(commands(device, channel).empty());

    holdKey(device, channel, setting.milliseconds + MARGIN_MS); // long: the state is ON, darker first
    CHECK(switched(device, channel) == Values{1});
    CHECK(commands(device, channel) == Values{DARKER, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "Each input has its own time for the long keypress", "[dimming]")
{
    ParameterImage image;
    image.setChannelWord(0, ChannelOffset::TIME, MILLISECONDS_FLAG | MILLISECONDS_200);
    image.setChannelWord(1, ChannelOffset::TIME, SECONDS_2);
    In2Device device;
    startDimming(device, image);

    holdKey(device, 0, MILLISECONDS_200 + MARGIN_MS);
    holdKey(device, 1, MILLISECONDS_200 + MARGIN_MS);
    CHECK(commands(device, 0) == Values{BRIGHTER, STOP});
    CHECK(commands(device, 1).empty());
    CHECK(switched(device, 1) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "An input dims brighter as long as its state is off", "[dimming]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    In2Device device;
    startDimming(device, image);

    for (unsigned press = 0; press < 3; press++)
    {
        holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    }
    CHECK(commands(device, channel) == Values{BRIGHTER, STOP, BRIGHTER, STOP, BRIGHTER, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "With the state on an input dims opposite to the last time, darker the first time",
                 "[dimming]")
{
    const uint8_t channel = GENERATE(0, 1);
    const uint8_t other = static_cast<uint8_t>(1 - channel);
    ParameterImage image;
    In2Device device;
    startDimming(device, image);

    writeStatus(device, channel, 1);
    for (unsigned press = 0; press < 3; press++)
    {
        holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    }
    CHECK(commands(device, channel) == Values{DARKER, STOP, BRIGHTER, STOP, DARKER, STOP});

    // the state off dims brighter, and it counts as the last time
    writeStatus(device, channel, 0);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    writeStatus(device, channel, 1);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, channel) ==
          Values{DARKER, STOP, BRIGHTER, STOP, DARKER, STOP, BRIGHTER, STOP, DARKER, STOP});

    // the other input has its own state
    holdKey(device, other, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, other) == Values{BRIGHTER, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "What the input switched itself is its state", "[dimming]")
{
    ParameterImage image;
    In2Device device;
    startDimming(device, image);

    holdKey(device, 0, SHORT_KEYPRESS_MS); // ON
    holdKey(device, 0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    holdKey(device, 0, SHORT_KEYPRESS_MS); // OFF
    holdKey(device, 0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(switched(device, 0) == Values{1, 0});
    CHECK(commands(device, 0) == Values{DARKER, STOP, BRIGHTER, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "The dim commands are the values of the parameters", "[dimming]")
{
    constexpr uint8_t DARKER_VALUE = 3;
    constexpr uint8_t BRIGHTER_VALUE = 11;
    ParameterImage image;
    image.setDimming(1, DimInput::Single);
    image.setChannelOctet(1, ChannelOffset::DARKER_COMMAND, DARKER_VALUE);
    image.setChannelOctet(1, ChannelOffset::BRIGHTER_COMMAND, BRIGHTER_VALUE);
    In2Device device;
    device.download(image, singleDimmingObjects());
    device.startUp();

    writeStatus(device, 1, 1);
    holdKey(device, 1, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    writeStatus(device, 1, 0);
    holdKey(device, 1, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, 1) == Values{DARKER_VALUE, STOP, BRIGHTER_VALUE, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "A key that is held at the start does nothing", "[dimming]")
{
    const uint8_t channel = GENERATE(0, 1);
    const unsigned heldMs = GENERATE(as<unsigned>{}, SHORT_KEYPRESS_MS, 2 * LONG_KEYPRESS_MS);
    ParameterImage image;
    image.setDimming(0, DimInput::Single);
    image.setDimming(1, DimInput::Single);
    In2Device device;
    device.download(image, singleDimmingObjects());
    device.setContact(channel, true);
    device.startUp();

    device.advance(heldMs);
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);

    holdKey(device, channel, SHORT_KEYPRESS_MS); // the next keypress counts
    CHECK(switched(device, channel) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "A key that is pressed during the start-up delay does nothing", "[dimming]")
{
    ParameterImage image;
    image.setDimming(0, DimInput::Single);
    In2Device device;
    device.download(image, singleDimmingObjects());
    device.powerUp();
    device.advance(SHORT_KEYPRESS_MS);
    device.setContact(0, true);
    device.advance(DEFAULT_STARTUP_DELAY_S * MILLISECONDS_PER_SECOND);
    device.clearSent();
    device.setContact(0, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "The status for toggling is requested at the start if the parameter says so",
                 "[dimming]")
{
    const bool requested = GENERATE(true, false);
    ParameterImage image;
    if (requested)
    {
        image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    }
    image.setDimming(0, DimInput::Single);
    image.setDimming(1, DimInput::Single);
    In2Device device;
    device.download(image, singleDimmingObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);

    unsigned expected = 0;
    if (requested)
    {
        expected = 1;
    }
    CHECK(device.sentCount(objectAddress(channelObject(0, OBJECT_DIM_STATUS)), APCI_GROUP_VALUE_READ_PDU) == expected);
    CHECK(device.sentCount(objectAddress(channelObject(1, OBJECT_DIM_STATUS)), APCI_GROUP_VALUE_READ_PDU) == expected);
    CHECK(device.sentCount(objectAddress(channelObject(0, OBJECT_DIM_VALUE)), APCI_GROUP_VALUE_READ_PDU) == 0);
    if (requested)
    {
        device.receiveResponse(objectAddress(channelObject(0, OBJECT_DIM_STATUS)), 1);
        device.clearSent();
        holdKey(device, 0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
        CHECK(commands(device, 0) == Values{DARKER, STOP});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Dimming with steps stays silent", "[dimming]")
{
    ParameterImage image;
    image.setDimming(0, DimInput::Steps);
    image.setDimming(1, DimInput::Single);
    In2Device device;
    device.download(image, singleDimmingObjects());
    device.startUp();

    holdKey(device, 0, SHORT_KEYPRESS_MS);
    holdKey(device, 0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);
    holdKey(device, 1, SHORT_KEYPRESS_MS);
    CHECK(switched(device, 1) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "One input switches and the other dims", "[dimming]")
{
    const uint8_t switching = GENERATE(0, 1);
    const uint8_t dimming = static_cast<uint8_t>(1 - switching);
    ParameterImage image;
    image.setSwitch(switching, Trigger::Closing, true);
    image.setDimming(dimming, DimInput::Single);
    In2Device device;
    device.download(image, singleDimmingObjects());
    device.startUp();

    holdKey(device, switching, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(switched(device, switching) == Values{1});
    CHECK(commands(device, switching).empty());
    holdKey(device, dimming, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, dimming) == Values{BRIGHTER, STOP});
    CHECK(switched(device, dimming).empty());
}

TEST_CASE_METHOD(In2TestFixture, "A new download with another function changes what the input does", "[dimming]")
{
    ParameterImage dimmingImage;
    dimmingImage.setDimming(0, DimInput::Single);
    ParameterImage switchingImage;
    switchingImage.setSwitch(0, Trigger::Closing, true);
    In2Device device;
    device.download(dimmingImage, singleDimmingObjects());
    device.startUp();
    holdKey(device, 0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    REQUIRE(commands(device, 0) == Values{BRIGHTER, STOP});

    device.stopApplication(); // the download
    device.download(switchingImage, singleDimmingObjects());
    device.startUp();
    holdKey(device, 0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, 0).empty());
    CHECK(switched(device, 0) == Values{1});
}

namespace
{
    constexpr uint8_t THRESHOLD = 127; //!< the value of the product, 50 %
    constexpr uint8_t DIM_VALUE_MAX = 255;

    void writeDimValue(In2Device& device, const uint8_t channel, const uint8_t value)
    {
        device.receiveWriteData(objectAddress(channelObject(channel, OBJECT_DIM_VALUE)), {value});
    }

    /// The device with two inputs that dim with the threshold, started
    void startThreshold(In2Device& device, ParameterImage& image)
    {
        image.setDimming(0, DimInput::SingleThreshold);
        image.setDimming(1, DimInput::SingleThreshold);
        device.download(image, singleDimmingObjects());
        device.startUp();
    }

    /// A status of the dim value and the direction it gives
    struct ValueDirection
    {
        uint8_t value;
        unsigned command;
    };
} // namespace

TEST_CASE_METHOD(In2TestFixture, "With the threshold a dim value below it dims brighter, otherwise darker",
                 "[dimming]")
{
    const uint8_t channel = GENERATE(0, 1);
    const ValueDirection dimValue = GENERATE(
            ValueDirection{0, BRIGHTER}, ValueDirection{THRESHOLD - 1, BRIGHTER}, ValueDirection{THRESHOLD, DARKER},
            ValueDirection{THRESHOLD + 1, DARKER}, ValueDirection{DIM_VALUE_MAX, DARKER});
    ParameterImage image;
    In2Device device;
    startThreshold(device, image);

    writeDimValue(device, channel, dimValue.value);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, channel) == Values{dimValue.command, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "With the threshold a dim value that the bus did not send counts as 0", "[dimming]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    In2Device device;
    startThreshold(device, image);

    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, channel) == Values{BRIGHTER, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "The threshold is the value of the parameter", "[dimming]")
{
    constexpr uint8_t OTHER_THRESHOLD = 50;
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setDimming(0, DimInput::SingleThreshold);
    image.setDimming(1, DimInput::SingleThreshold);
    image.setChannelOctet(channel, ChannelOffset::DIM_THRESHOLD, OTHER_THRESHOLD);
    In2Device device;
    device.download(image, singleDimmingObjects());
    device.startUp();

    writeDimValue(device, channel, OTHER_THRESHOLD - 1);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    writeDimValue(device, channel, OTHER_THRESHOLD);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, channel) == Values{BRIGHTER, STOP, DARKER, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "With the threshold the last dim value counts, not the state or the last direction",
                 "[dimming]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    In2Device device;
    startThreshold(device, image);

    writeStatus(device, channel, 1); // the state on would dim darker without the threshold
    writeDimValue(device, channel, 10);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    writeStatus(device, channel, 0);
    writeDimValue(device, channel, 200);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, channel) == Values{BRIGHTER, STOP, BRIGHTER, STOP, DARKER, STOP, DARKER, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "With the threshold a short keypress toggles", "[dimming]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    In2Device device;
    startThreshold(device, image);

    holdKey(device, channel, SHORT_KEYPRESS_MS);
    holdKey(device, channel, SHORT_KEYPRESS_MS);
    CHECK(switched(device, channel) == Values{1, 0});
    CHECK(commands(device, channel).empty());
}

TEST_CASE_METHOD(In2TestFixture, "The status of the dim value is requested at the start only with the threshold",
                 "[dimming]")
{
    ParameterImage image;
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    image.setDimming(0, DimInput::SingleThreshold);
    image.setDimming(1, DimInput::Single);
    In2Device device;
    device.download(image, singleDimmingObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);

    CHECK(device.sentCount(objectAddress(channelObject(0, OBJECT_DIM_STATUS)), APCI_GROUP_VALUE_READ_PDU) == 1);
    CHECK(device.sentCount(objectAddress(channelObject(0, OBJECT_DIM_VALUE)), APCI_GROUP_VALUE_READ_PDU) == 1);
    CHECK(device.sentCount(objectAddress(channelObject(1, OBJECT_DIM_STATUS)), APCI_GROUP_VALUE_READ_PDU) == 1);
    CHECK(device.sentCount(objectAddress(channelObject(1, OBJECT_DIM_VALUE)), APCI_GROUP_VALUE_READ_PDU) == 0);

    device.receiveResponseData(objectAddress(channelObject(0, OBJECT_DIM_VALUE)), {200});
    device.clearSent();
    holdKey(device, 0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device, 0) == Values{DARKER, STOP});
}
