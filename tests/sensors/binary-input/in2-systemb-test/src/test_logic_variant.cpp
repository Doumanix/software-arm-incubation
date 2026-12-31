/*
 *  test_logic_variant.cpp - The logics of the devices with 4 and 6 inputs: every contact has its own octet.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"
#include "logic_support.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr uint8_t UNKNOWN_CODE = 3;

    using Values = std::vector<unsigned>;

    /// The numbers of the logics 0 to CHANNELS - 1
    std::vector<uint8_t> logicNumbers()
    {
        std::vector<uint8_t> logics;
        for (uint8_t logic = 0; logic < CHANNELS; logic++)
        {
            logics.push_back(logic);
        }
        return logics;
    }

    /// A logic that sends its value when the result changes and has no input yet
    LogicSetup changeLogic()
    {
        LogicSetup setup;
        setup.sendCondition = LogicCode::SEND_ON_CHANGE;
        return setup;
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Logic: Every contact has its own octet and acts on its own logic", "[logic]")
{
    // The logic n has only the contact n (the octet 3 + n of the logic), as a contact of the first pair or of the last
    ParameterImage image = logicImage();
    for (uint8_t input = 0; input < CHANNELS; input++)
    {
        image.setLogic(input, changeLogic());
        image.setLogicContact(input, input, LogicCode::CONTACT_CLOSED_IS_ONE);
    }
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf(logicNumbers()));

    for (uint8_t input = 0; input < CHANNELS; input++)
    {
        moveLogicContact(device, input, true);
        moveLogicContact(device, input, false);
        for (uint8_t logic = 0; logic < CHANNELS; logic++)
        {
            if (logic == input)
            {
                CHECK(outputWrites(device, logic) == Values{1, 0});
            }
            else
            {
                CHECK(outputWrites(device, logic).empty());
            }
        }
        device.clearSent();
    }
}

TEST_CASE_METHOD(In2TestFixture, "Logic: AND over all contacts of the device", "[logic]")
{
    LogicSetup setup = changeLogic();
    setup.operation = LogicCode::OPERATION_AND;
    setup.sendCondition = LogicCode::SEND_NEVER;
    ParameterImage image = logicImage();
    image.setLogic(0, setup);
    for (uint8_t input = 0; input < CHANNELS; input++)
    {
        image.setLogicContact(0, input, LogicCode::CONTACT_CLOSED_IS_ONE);
    }
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({0}));

    for (uint8_t input = 0; input < CHANNELS; input++)
    {
        CHECK(readOutput(device, 0) == 0);
        moveLogicContact(device, input, true);
    }
    CHECK(readOutput(device, 0) == 1);

    // One contact that opens, whichever it is, makes the result 0
    const uint8_t opening = GENERATE_COPY(range<uint8_t>(0, CHANNELS));
    moveLogicContact(device, opening, false);
    CHECK(readOutput(device, 0) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Logic: Contacts of different pairs that change in the same pass are evaluated once",
                 "[logic]")
{
    // OR of a contact that is 1 when open and one that is 1 when closed: the result is 1 before and after both
    // change, but 0 if the first one is evaluated alone. Both orders, so each contact is the first one once.
    constexpr uint8_t FIRST_PAIR_CONTACT = 0;
    constexpr uint8_t LAST_PAIR_CONTACT = CHANNELS - 1;
    const bool firstIsInverted = GENERATE(false, true);
    uint8_t firstCode = LogicCode::CONTACT_CLOSED_IS_ONE;
    uint8_t lastCode = LogicCode::CONTACT_CLOSED_IS_ZERO;
    if (firstIsInverted)
    {
        firstCode = LogicCode::CONTACT_CLOSED_IS_ZERO;
        lastCode = LogicCode::CONTACT_CLOSED_IS_ONE;
    }
    LogicSetup setup = changeLogic();
    ParameterImage image = logicImage();
    image.setLogic(0, setup);
    image.setLogicContact(0, FIRST_PAIR_CONTACT, firstCode);
    image.setLogicContact(0, LAST_PAIR_CONTACT, lastCode);
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({0}));

    device.setContact(FIRST_PAIR_CONTACT, true);
    device.setContact(LAST_PAIR_CONTACT, true);
    device.advance(LOGIC_DEBOUNCE_MS + 3);
    CHECK(outputWrites(device, 0).empty());
    CHECK(readOutput(device, 0) == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Logic: The octets behind the last input are not read", "[logic]")
{
    // The octet behind the last input holds the setting of an input that this device does not have
    constexpr uint8_t BEHIND_LAST = CHANNELS;
    const uint8_t code = GENERATE(UNKNOWN_CODE, LogicCode::CONTACT_CLOSED_IS_ONE);
    LogicSetup working = changeLogic();
    working.sendCondition = LogicCode::SEND_ON_INPUT;
    ParameterImage image = logicImage();
    image.setLogic(0, working);
    image.setLogicContact(0, 0, LogicCode::CONTACT_CLOSED_IS_ONE);
    image.setLogicContact(0, BEHIND_LAST, code);
    // A logic with nothing but such an octet has no input and stays silent
    image.setLogic(1, working);
    image.setLogicContact(1, BEHIND_LAST, code);
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({0, 1}));

    moveLogicContact(device, 0, true);
    moveLogicContact(device, CHANNELS - 1, true);
    CHECK(outputWrites(device, 0) == Values{1});
    CHECK(outputWrites(device, 1).empty());
}
