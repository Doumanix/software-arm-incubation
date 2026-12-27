/*
 *  test_toggle.cpp - The function "Switch": toggling, its status object and the additional object.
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
    constexpr uint8_t READ_STATUS_AT_START = 0x02; //!< bit 6 of the octet at offset 2004

    using Values = std::vector<unsigned>;

    /// The objects 0 to 2 of both channels, as the ETS loads them for switching and toggling
    std::vector<GroupObjectSetup> togglingObjects()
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

    /// Closes and opens the contact @p count times, the values the toggling object has sent are returned
    Values closeAndOpen(In2Device& device, const uint8_t channel, const unsigned count)
    {
        for (unsigned press = 0; press < count; press++)
        {
            device.moveContact(channel, true);
            device.moveContact(channel, false);
        }
        return device.written(channelObject(channel, OBJECT_SWITCH));
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Toggling on closing sends the opposite value with every closing", "[toggle]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setToggle(channel, Trigger::Closing);
    In2Device device;
    device.download(image, togglingObjects());
    device.startUp();

    CHECK(closeAndOpen(device, channel, 3) == Values{1, 0, 1});
    CHECK(device.sentCount() == 3);
}

TEST_CASE_METHOD(In2TestFixture, "Toggling on opening sends the opposite value with every opening", "[toggle]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setToggle(channel, Trigger::Opening);
    In2Device device;
    device.download(image, togglingObjects());
    device.startUp();

    device.moveContact(channel, true);
    CHECK(device.sentCount() == 0);
    device.moveContact(channel, false);
    CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{1});
    CHECK(closeAndOpen(device, channel, 2) == Values{1, 0, 1});
}

TEST_CASE_METHOD(In2TestFixture, "Toggling on both edges sends the opposite value with every contact change",
                 "[toggle]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setToggleBothEdges(channel);
    In2Device device;
    device.download(image, togglingObjects());
    device.startUp();

    device.moveContact(channel, true);
    device.moveContact(channel, false);
    device.moveContact(channel, true);
    CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{1, 0, 1});
    CHECK(device.sentCount() == 3);
}

TEST_CASE_METHOD(In2TestFixture, "Toggling follows the status the bus writes", "[toggle]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setToggle(channel, Trigger::Closing);
    In2Device device;
    device.download(image, togglingObjects());
    device.startUp();
    const uint16_t statusAddress = objectAddress(channelObject(channel, OBJECT_STATUS));

    device.receiveWrite(statusAddress, 1);
    device.moveContact(channel, true);
    device.moveContact(channel, false);
    device.receiveWrite(statusAddress, 0);
    device.moveContact(channel, true);
    device.moveContact(channel, false);
    CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{0, 1});
}

TEST_CASE_METHOD(In2TestFixture, "The status is requested at the start if the parameter says so", "[toggle]")
{
    ParameterImage image;
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    image.setToggle(0, Trigger::Closing);
    image.setSwitch(1, Trigger::Closing, true);
    In2Device device;
    device.download(image, togglingObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * 1000);

    // only the toggling input asks, the answer sets its state
    CHECK(device.sentCount(objectAddress(channelObject(0, OBJECT_STATUS)), APCI_GROUP_VALUE_READ_PDU) == 1);
    CHECK(device.sentCount(objectAddress(channelObject(1, OBJECT_STATUS)), APCI_GROUP_VALUE_READ_PDU) == 0);
    device.receiveResponse(objectAddress(channelObject(0, OBJECT_STATUS)), 1);
    device.clearSent();
    device.moveContact(0, true);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "The status is not requested without the parameter", "[toggle]")
{
    ParameterImage image;
    image.setToggle(0, Trigger::Closing);
    In2Device device;
    device.download(image, togglingObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * 1000);
    CHECK(device.sentCount(objectAddress(channelObject(0, OBJECT_STATUS)), APCI_GROUP_VALUE_READ_PDU) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Toggling on one edge sends a fixed value on the additional object", "[toggle]")
{
    const AdditionalObject fixed = GENERATE(AdditionalObject::FixedOn, AdditionalObject::FixedOff);
    const bool value = (fixed == AdditionalObject::FixedOn);
    ParameterImage image;
    image.setToggle(0, Trigger::Closing, fixed);
    In2Device device;
    device.download(image, togglingObjects());
    device.startUp();

    CHECK(closeAndOpen(device, 0, 2) == Values{1, 0});
    CHECK(device.written(channelObject(0, OBJECT_ADDITIONAL)) == Values{value, value});
}

TEST_CASE_METHOD(In2TestFixture, "Toggling sends the opposite value on the inverted additional object", "[toggle]")
{
    const Trigger when = GENERATE(Trigger::Closing, Trigger::Opening);
    ParameterImage image;
    image.setToggle(1, when, AdditionalObject::Inverted);
    In2Device device;
    device.download(image, togglingObjects());
    device.startUp();

    CHECK(closeAndOpen(device, 1, 2) == Values{1, 0});
    CHECK(device.written(channelObject(1, OBJECT_ADDITIONAL)) == Values{0, 1});
}

TEST_CASE_METHOD(In2TestFixture, "Toggling on both edges sends the same or the opposite value on the additional object",
                 "[toggle]")
{
    const AdditionalObject additional = GENERATE(AdditionalObject::SameValue, AdditionalObject::Inverted);
    ParameterImage image;
    image.setToggleBothEdges(0, additional);
    In2Device device;
    device.download(image, togglingObjects());
    device.startUp();

    device.moveContact(0, true);
    device.moveContact(0, false);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1, 0});
    if (additional == AdditionalObject::Inverted)
    {
        CHECK(device.written(channelObject(0, OBJECT_ADDITIONAL)) == Values{0, 1});
    }
    else
    {
        CHECK(device.written(channelObject(0, OBJECT_ADDITIONAL)) == Values{1, 0});
    }
}
