/*
 *  test_switch.cpp - The function "Switch": switching and toggling on contact changes.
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
    constexpr unsigned SETTLE_MS = 500;

    /// The objects 0 to 2 of both channels, as the ETS loads them for switching and toggling
    std::vector<GroupObjectSetup> switchingObjects()
    {
        std::vector<GroupObjectSetup> objects;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            objects.push_back(groupObject(channelObject(channel, OBJECT_SWITCH), FLAGS_COMM_TRANS));
            objects.push_back(groupObject(channelObject(channel, OBJECT_STATUS), FLAGS_WRITE_COMM_TRANS_UPDATE));
            objects.push_back(groupObject(channelObject(channel, OBJECT_ADDITIONAL), FLAGS_COMM_TRANS));
        }
        return objects;
    }

    using Values = std::vector<unsigned>;

    /// The value the additional object sends when switching @p value
    bool additionalValueOf(const AdditionalObject additional, const bool value)
    {
        if (additional == AdditionalObject::Inverted)
        {
            return !value;
        }
        return value;
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Switching sends the value when the contact closes", "[switch]")
{
    const uint8_t channel = GENERATE(0, 1);
    const bool value = GENERATE(true, false);
    ParameterImage image;
    image.setSwitch(channel, Trigger::Closing, value);
    In2Device device;
    device.download(image, switchingObjects());
    device.startUp();

    device.moveContact(channel, true);
    CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{value});
    device.moveContact(channel, false);
    CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{value});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Switching sends the value when the contact opens", "[switch]")
{
    const uint8_t channel = GENERATE(0, 1);
    const bool value = GENERATE(true, false);
    ParameterImage image;
    image.setSwitch(channel, Trigger::Opening, value);
    In2Device device;
    device.download(image, switchingObjects());
    device.startUp();

    device.moveContact(channel, true);
    CHECK(device.sentCount() == 0);
    device.moveContact(channel, false);
    CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{value});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "The channels switch independently", "[switch]")
{
    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    image.setSwitch(1, Trigger::Closing, false);
    In2Device device;
    device.download(image, switchingObjects());
    device.startUp();

    device.moveContact(1, true);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)).empty());
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "A contact change is sent after the debounce time", "[switch]")
{
    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    In2Device device;
    device.download(image, switchingObjects());
    device.startUp();

    device.setContact(0, true);
    device.advance(DEBOUNCE_MS - 2);
    CHECK(device.sentCount() == 0);
    device.advance(SETTLE_MS);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "Bounce shorter than the debounce time sends nothing", "[switch]")
{
    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    In2Device device;
    device.download(image, switchingObjects());
    device.startUp();

    constexpr unsigned BOUNCES = 3;
    for (unsigned bounce = 0; bounce < BOUNCES; bounce++)
    {
        device.setContact(0, true);
        device.advance(DEBOUNCE_MS / 2);
        device.setContact(0, false);
        device.advance(DEBOUNCE_MS / 2);
    }
    device.advance(SETTLE_MS);
    CHECK(device.sentCount() == 0);

    // after the bounce the contact stays closed
    device.moveContact(0, true);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "The debounce time of the parameters counts", "[switch]")
{
    constexpr unsigned LONG_DEBOUNCE_MS = 100;
    ParameterImage image;
    image.setOctet(ParameterOffset::DEBOUNCE_TIME, LONG_DEBOUNCE_MS);
    image.setSwitch(0, Trigger::Closing, true);
    In2Device device;
    device.download(image, switchingObjects());
    device.startUp();

    // longer than the default debounce time and shorter than the loaded one: bounce
    device.setContact(0, true);
    device.advance(LONG_DEBOUNCE_MS - 2);
    device.setContact(0, false);
    device.advance(SETTLE_MS);
    CHECK(device.sentCount() == 0);

    device.setContact(0, true);
    device.advance(LONG_DEBOUNCE_MS + 2);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "The state of the contacts at the start is not a contact change", "[switch]")
{
    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    image.setSwitch(1, Trigger::Opening, true);
    In2Device device;
    device.download(image, switchingObjects());
    device.setContact(0, true);
    device.setContact(1, true);
    device.powerUp();
    device.advance(DEFAULT_STARTUP_DELAY_S * 1000 + SETTLE_MS);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)).empty());
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)).empty());
}

TEST_CASE_METHOD(In2TestFixture, "A contact change during the start-up delay is not sent", "[switch]")
{
    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    In2Device device;
    device.download(image, switchingObjects());
    device.powerUp();
    device.advance(SETTLE_MS);
    device.moveContact(0, true);
    device.advance(DEFAULT_STARTUP_DELAY_S * 1000 + SETTLE_MS);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)).empty());
}

TEST_CASE_METHOD(In2TestFixture, "The additional object of switching sends the same or the opposite value", "[switch]")
{
    const bool value = GENERATE(true, false);
    const AdditionalObject additional = GENERATE(AdditionalObject::SameValue, AdditionalObject::Inverted);
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setSwitch(channel, Trigger::Closing, value, additional);
    In2Device device;
    device.download(image, switchingObjects());
    device.startUp();

    device.moveContact(channel, true);
    CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{value});
    CHECK(device.written(channelObject(channel, OBJECT_ADDITIONAL)) == Values{additionalValueOf(additional, value)});
}

TEST_CASE_METHOD(In2TestFixture, "Without an additional object only the object of the function sends", "[switch]")
{
    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    In2Device device;
    device.download(image, switchingObjects());
    device.startUp();
    device.moveContact(0, true);
    CHECK(device.written(channelObject(0, OBJECT_ADDITIONAL)).empty());
}

TEST_CASE_METHOD(In2TestFixture, "A channel with a function that is not supported stays silent", "[switch]")
{
    // Settings the product knows, which this device does not support, and values it never writes
    constexpr uint8_t OTHER_FUNCTION = 5;
    constexpr uint8_t UNKNOWN_SUB_TYPE = 7;
    constexpr uint8_t UNKNOWN_TRIGGER = 2;
    constexpr uint8_t UNKNOWN_VALUE_TYPE = 9;
    const uint32_t offset = GENERATE(ChannelOffset::MAIN_TYPE, ChannelOffset::SUB_TYPE, ChannelOffset::TRIGGER,
                                     ChannelOffset::VALUE_TYPE);
    uint8_t value = OTHER_FUNCTION;
    if (offset == ChannelOffset::SUB_TYPE)
    {
        value = UNKNOWN_SUB_TYPE;
    }
    else if (offset == ChannelOffset::TRIGGER)
    {
        value = UNKNOWN_TRIGGER;
    }
    else if (offset == ChannelOffset::VALUE_TYPE)
    {
        value = UNKNOWN_VALUE_TYPE;
    }

    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    image.setSwitch(1, Trigger::Closing, true);
    image.setChannelOctet(0, offset, value);
    In2Device device;
    device.download(image, switchingObjects());
    device.startUp();

    device.moveContact(0, true);
    device.moveContact(0, false);
    CHECK(device.sentCount() == 0);
    // the other channel works
    device.moveContact(1, true);
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture,
                 "The additional object belongs to the group control unless the time octets say otherwise", "[switch]")
{
    // Times of a long keypress of the group control: 0 is the basic setting, 33268 is 0.5 s, 12 is 12 s
    const uint16_t longKeypressTime = GENERATE(0, 33268, 12);
    const bool toggling = GENERATE(false, true);
    ParameterImage image;
    if (toggling)
    {
        image.setToggle(0, Trigger::Closing, AdditionalObject::Inverted);
    }
    else
    {
        image.setSwitch(0, Trigger::Closing, true, AdditionalObject::SameValue);
    }
    image.setChannelWord(0, ChannelOffset::TIME, longKeypressTime);
    In2Device device;
    device.download(image, switchingObjects());
    device.startUp();

    // only the main object works, the group of the long keypress is not supported
    device.moveContact(0, true);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
    CHECK(device.written(channelObject(0, OBJECT_ADDITIONAL)).empty());
}
