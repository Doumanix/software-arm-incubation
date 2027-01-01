/*
 *  test_led_contact.cpp - The function "LED output": the channel has no contact.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"
#include "led_support.h"
#include "logic_support.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr uint8_t LED_CHANNEL = 0;
    constexpr uint8_t NEIGHBOUR = 1;
    constexpr unsigned BLINK_MS = 2100; //!< two periods of blinking and a little more
    constexpr uint8_t MAIN_TYPE_SWITCH = 0;
    constexpr uint8_t SUB_TYPE_PAIR_FIRST = 25;
    constexpr uint8_t CODE_ON = 1;
    constexpr uint8_t TRIGGER_CLOSING_OCTET = 1;

    using Values = std::vector<unsigned>;

    const LedSetup BLINKING{LedCode::ACTIVE_AT_ONE, LedCode::BEHAVIOUR_BLINKING, LedCode::UNDEFINED_OFF};

    /// The object of the LED channel and the objects of the first logic
    std::vector<GroupObjectSetup> ledAndLogicObjects()
    {
        std::vector<GroupObjectSetup> objects = ledObjects(LED_CHANNEL);
        const std::vector<GroupObjectSetup> logic = logicObjectsOf({0});
        objects.insert(objects.end(), logic.begin(), logic.end());
        return objects;
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "LED output: A logic sees the channel as an open contact and no change", "[switch]")
{
    struct Row
    {
        uint8_t operation;
        uint8_t contact;
    };
    // With the contact of the LED channel as the first input the result follows the second input only if the LED
    // channel is open: closed is 1 with the first row, open is 1 with the second one
    const Row row = GENERATE(values<Row>({{LogicCode::OPERATION_OR, LogicCode::CONTACT_CLOSED_IS_ONE},
                                          {LogicCode::OPERATION_AND, LogicCode::CONTACT_CLOSED_IS_ZERO}}));
    LogicSetup setup;
    setup.operation = row.operation;
    setup.sendCondition = LogicCode::SEND_ON_CHANGE;
    setup.contactA = row.contact;
    setup.contactB = LogicCode::CONTACT_CLOSED_IS_ONE;
    ParameterImage image = logicImage();
    image.setLogic(0, setup);
    image.setLed(LED_CHANNEL, BLINKING);
    In2Device device;
    startLogicDevice(device, image, ledAndLogicObjects());

    // The LED goes on and off, its pin is high and low
    receiveLedValue(device, LED_CHANNEL, 1);
    device.advance(BLINK_MS, LED_OBSERVE_STEP_MS);
    receiveLedValue(device, LED_CHANNEL, 0);
    device.advance(BLINK_MS, LED_OBSERVE_STEP_MS);
    CHECK(outputWrites(device, 0).empty());

    moveLogicContact(device, NEIGHBOUR, true);
    CHECK(outputWrites(device, 0) == Values{1});
    moveLogicContact(device, NEIGHBOUR, false);
    CHECK(outputWrites(device, 0) == Values{1, 0});
}

TEST_CASE_METHOD(In2TestFixture, "LED output: The next channel works as before while the LED blinks", "[switch]")
{
    ParameterImage image;
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    image.setSwitch(NEIGHBOUR, Trigger::Closing, true);
    image.setLed(LED_CHANNEL, BLINKING);
    std::vector<GroupObjectSetup> objects = ledObjects(LED_CHANNEL);
    objects.push_back(groupObject(channelObject(NEIGHBOUR, OBJECT_SWITCH), FLAGS_READ_COMM_TRANS));
    In2Device device;
    startLedDevice(device, image, objects);
    device.advance(1);
    device.clearSent();

    receiveLedValue(device, LED_CHANNEL, 1);
    device.moveContact(NEIGHBOUR, true);
    CHECK(device.written(channelObject(NEIGHBOUR, OBJECT_SWITCH)) == Values{1});
    device.advance(BLINK_MS, LED_OBSERVE_STEP_MS);
    CHECK(device.written(channelObject(NEIGHBOUR, OBJECT_SWITCH)) == Values{1});
    CHECK(device.written(channelObject(LED_CHANNEL, OBJECT_SWITCH)).empty());
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "LED output: The second input of a pair as an LED leaves the pair incomplete",
                 "[switch]")
{
    ParameterImage image;
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    image.setLed(NEIGHBOUR, BLINKING);
    image.setChannelOctet(LED_CHANNEL, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
    image.setChannelOctet(LED_CHANNEL, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_FIRST);
    image.setChannelOctet(LED_CHANNEL, ChannelOffset::TRIGGER, TRIGGER_CLOSING_OCTET);
    image.setChannelOctet(LED_CHANNEL, ChannelOffset::VALUE_TYPE, CODE_ON);
    std::vector<GroupObjectSetup> objects = ledObjects(NEIGHBOUR);
    objects.push_back(groupObject(channelObject(LED_CHANNEL, OBJECT_SWITCH), FLAGS_COMM_TRANS));
    In2Device device;
    startLedDevice(device, image, objects);
    device.advance(1);
    device.clearSent();

    device.moveContact(LED_CHANNEL, true);
    device.moveContact(LED_CHANNEL, false);
    receiveLedValue(device, NEIGHBOUR, 1);
    CHECK(ledLit(device, NEIGHBOUR));
    device.advance(BLINK_MS, LED_OBSERVE_STEP_MS);
    CHECK(device.sentCount() == 0);
}
