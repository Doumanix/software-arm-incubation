/*
 *  test_logic_output.cpp - The output of the logics: sending conditions, values and object types.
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
    constexpr uint8_t FIRST_LOGIC = 0;
    constexpr unsigned SEND_LIMIT_WAIT_MS = 100; //!< more than the pause the sblib keeps between two telegrams
    constexpr uint8_t UPPER_BITS_ONLY = 0xFE;    //!< a value octet of which the lowest bit is 0

    using Values = std::vector<unsigned>;
} // namespace

namespace
{
    struct SendRow
    {
        uint8_t sendCondition;
        Values expected; //!< the values sent for the results 1, 0 and 0 again
        Values held;     //!< what a read request finds after each of the three telegrams
    };

    /// A logic of the external object A, which sends its value for the result as the sending condition says
    ParameterImage imageOfExternalLogic(const LogicSetup& setup)
    {
        ParameterImage image = logicImage();
        image.setLogic(FIRST_LOGIC, setup);
        return image;
    }

    LogicSetup externalSetup(const uint8_t sendCondition)
    {
        LogicSetup setup;
        setup.externalA = LogicCode::EXTERNAL_NORMAL;
        setup.sendCondition = sendCondition;
        return setup;
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "The sending condition decides when the output sends", "[logic-output]")
{
    const SendRow row = GENERATE(values<SendRow>({{LogicCode::SEND_NEVER, {}, {1, 0, 0}},
                                                  {LogicCode::SEND_ON_INPUT, {1, 0, 0}, {1, 0, 0}},
                                                  {LogicCode::SEND_ON_CHANGE, {1, 0}, {1, 0, 0}},
                                                  {LogicCode::SEND_ONLY_ZERO, {0}, {0, 0, 0}},
                                                  {LogicCode::SEND_ONLY_ONE, {1}, {1, 1, 1}}}));
    In2Device device;
    startLogicDevice(device, imageOfExternalLogic(externalSetup(row.sendCondition)), logicObjectsOf({FIRST_LOGIC}));

    // The result rises, falls and stays. With the condition 0 the object holds the value for the result, with the
    // others the value that was sent last (the value of the start before that)
    Values sent;
    Values held;
    const Values results = {1, 0, 0};
    for (const unsigned result: results)
    {
        receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, result);
        const Values now = outputWrites(device, FIRST_LOGIC);
        sent.insert(sent.end(), now.begin(), now.end());
        held.push_back(readOutput(device, FIRST_LOGIC));
    }
    CHECK(sent == row.expected);
    CHECK(held == row.held);
}

TEST_CASE_METHOD(In2TestFixture, "The inversion changes the result before the sending condition", "[logic-output]")
{
    LogicSetup setup = externalSetup(LogicCode::SEND_ONLY_ONE);
    setup.invertOutput = true;
    In2Device device;
    startLogicDevice(device, imageOfExternalLogic(setup), logicObjectsOf({FIRST_LOGIC}));

    // The result is 1 at the start, 1 on the external object makes it 0, which this logic does not send
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    CHECK(outputWrites(device, FIRST_LOGIC).empty());
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 0);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "Sending on input sends for every change of a contact input", "[logic-output]")
{
    const uint8_t sendCondition = GENERATE(LogicCode::SEND_ON_INPUT, LogicCode::SEND_ON_CHANGE);
    LogicSetup setup;
    setup.sendCondition = sendCondition;
    setup.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    setup.contactB = LogicCode::CONTACT_CLOSED_IS_ONE;
    In2Device device;
    startLogicDevice(device, imageOfExternalLogic(setup), logicObjectsOf({FIRST_LOGIC}));

    moveLogicContact(device, 0, true);
    moveLogicContact(device, 1, true); // the result stays 1
    Values expected = {1};
    if (sendCondition == LogicCode::SEND_ON_INPUT)
    {
        expected = {1, 1};
    }
    CHECK(outputWrites(device, FIRST_LOGIC) == expected);
}

TEST_CASE_METHOD(In2TestFixture, "A logic with AND and one contact sends its value when the contact closes",
                 "[logic-output]")
{
    const uint8_t value = GENERATE(0, 1);
    LogicSetup setup;
    setup.operation = LogicCode::OPERATION_AND;
    setup.sendCondition = LogicCode::SEND_ONLY_ONE;
    setup.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    setup.valueForOne = value;
    In2Device device;
    startLogicDevice(device, imageOfExternalLogic(setup), logicObjectsOf({FIRST_LOGIC}));

    moveLogicContact(device, 0, true);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{value});
    moveLogicContact(device, 0, false);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{value});
}

TEST_CASE_METHOD(In2TestFixture, "A read request finds the value for the result, not the result", "[logic-output]")
{
    // "Send value when the contact closes" with the value 0: AND with one input, the condition 6 and the value 0.
    // The contact is closed at the start, the result is 1 and the value for it 0
    LogicSetup setup;
    setup.operation = LogicCode::OPERATION_AND;
    setup.sendCondition = LogicCode::SEND_ONLY_ONE;
    setup.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    setup.valueForOne = 0;
    In2Device device;
    device.download(imageOfExternalLogic(setup), logicObjectsOf({FIRST_LOGIC}));
    device.setContact(0, true);
    device.powerUpKeepingSent();
    device.advance(LOGIC_DEBOUNCE_MS);
    CHECK(device.sentCount() == 0);
    CHECK(readOutput(device, FIRST_LOGIC) == 0);

    moveLogicContact(device, 0, false);
    moveLogicContact(device, 0, true);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{0});
    CHECK(readOutput(device, FIRST_LOGIC) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "With the condition 0 the object holds the value for the result", "[logic-output]")
{
    LogicSetup setup = externalSetup(LogicCode::SEND_NEVER);
    setup.valueForZero = 1;
    setup.valueForOne = 0;
    In2Device device;
    startLogicDevice(device, imageOfExternalLogic(setup), logicObjectsOf({FIRST_LOGIC}));

    CHECK(readOutput(device, FIRST_LOGIC) == 1);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    CHECK(readOutput(device, FIRST_LOGIC) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A telegram that waits is not changed by the next evaluation, condition 6",
                 "[logic-output]")
{
    In2Device device;
    startLogicDevice(device, imageOfExternalLogic(externalSetup(LogicCode::SEND_ONLY_ONE)),
                     logicObjectsOf({FIRST_LOGIC}));

    // The second 1 has to wait for the send limit of the sblib; the 0 after it sends nothing and must not change it
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 0);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 0);
    device.advance(SEND_LIMIT_WAIT_MS);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{1, 1});
    CHECK(readOutput(device, FIRST_LOGIC) == 1);
}

TEST_CASE_METHOD(In2TestFixture, "A telegram that waits is not changed by the next evaluation, condition 5",
                 "[logic-output]")
{
    LogicSetup setup = externalSetup(LogicCode::SEND_ONLY_ZERO);
    setup.externalA = LogicCode::EXTERNAL_NORMAL_PREALLOCATED;
    In2Device device;
    startLogicDevice(device, imageOfExternalLogic(setup), logicObjectsOf({FIRST_LOGIC}));

    // The result is 1 at the start; the second 0 waits, the 1 after it sends nothing and must not change it
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 0);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 0);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    device.advance(SEND_LIMIT_WAIT_MS);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{0, 0});
    CHECK(readOutput(device, FIRST_LOGIC) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Only the lowest bit of the value of a 1 bit output counts", "[logic-output]")
{
    LogicSetup setup = externalSetup(LogicCode::SEND_ON_CHANGE);
    // The ETS does not store this value for a 1 bit output (only the lowest bit is a value); robustness case
    setup.valueForOne = UPPER_BITS_ONLY;
    In2Device device;
    startLogicDevice(device, imageOfExternalLogic(setup), logicObjectsOf({FIRST_LOGIC}));

    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "An output that is not a 1 bit object gets no result and sends nothing",
                 "[logic-output]")
{
    const uint8_t sendCondition = GENERATE(LogicCode::SEND_NEVER, LogicCode::SEND_ON_INPUT, LogicCode::SEND_ON_CHANGE,
                                           LogicCode::SEND_ONLY_ZERO, LogicCode::SEND_ONLY_ONE);
    const uint8_t type = GENERATE(BIT_2, BYTE_1);
    In2Device device;
    startLogicDevice(device, imageOfExternalLogic(externalSetup(sendCondition)), logicObjects(FIRST_LOGIC, type));

    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 0);
    CHECK(device.sentCount() == 0);
    CHECK(readOutput(device, FIRST_LOGIC) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "An output without a descriptor sends nothing", "[logic-output]")
{
    const uint8_t sendCondition = GENERATE(LogicCode::SEND_ON_INPUT, LogicCode::SEND_ON_CHANGE);
    const uint16_t output = logicObject(FIRST_LOGIC, OBJECT_LOGIC_OUTPUT);
    const std::vector<GroupObjectSetup> objects = {
            groupObject(logicObject(FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A), FLAGS_WRITE_COMM_TRANS_UPDATE),
            {output, 0, objectAddress(output), BIT_1}};
    In2Device device;
    startLogicDevice(device, imageOfExternalLogic(externalSetup(sendCondition)), objects);

    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    CHECK(device.sentCount() == 0);
}
