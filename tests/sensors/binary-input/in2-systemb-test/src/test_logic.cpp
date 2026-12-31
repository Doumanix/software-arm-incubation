/*
 *  test_logic.cpp - The logics: combining contacts and external objects, the contacts, the start and the silent logics.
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
    constexpr uint8_t SECOND_LOGIC = 1;
    constexpr uint8_t EIGHTH_LOGIC = 7;
    constexpr unsigned INPUT_COUNT = 4; //!< contact A and B, external object A and B
    constexpr unsigned START_DELAY_S = 2;
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    constexpr unsigned START_DELAY_MS = START_DELAY_S * MILLISECONDS_PER_SECOND;
    constexpr uint8_t UNKNOWN_CODE = 3;
    constexpr uint8_t OPERATION_SEND_VALUE_ON_CONTACT = 2; //!< a code of the ETS product that is no logic

    using Values = std::vector<unsigned>;

    /// The logic with the inputs @p input (0 and 1 the contacts, 2 and 3 the external objects) set to @p mode
    LogicSetup withInput(LogicSetup setup, const unsigned input, const uint8_t mode)
    {
        if (input == 0)
        {
            setup.contactA = mode;
        }
        else if (input == 1)
        {
            setup.contactB = mode;
        }
        else if (input == 2)
        {
            setup.externalA = mode;
        }
        else
        {
            setup.externalB = mode;
        }
        return setup;
    }

    /// The setting of the input @p input that makes it count as it is or inverted
    uint8_t inputMode(const unsigned input, const bool inverted)
    {
        if (input < CHANNELS)
        {
            if (inverted)
            {
                return LogicCode::CONTACT_CLOSED_IS_ZERO;
            }
            return LogicCode::CONTACT_CLOSED_IS_ONE;
        }
        if (inverted)
        {
            return LogicCode::EXTERNAL_INVERTED;
        }
        return LogicCode::EXTERNAL_NORMAL;
    }

    /// Makes the input @p input true or false, as its setting "normal" says
    void setInput(In2Device& device, const unsigned input, const bool value)
    {
        if (input < CHANNELS)
        {
            moveLogicContact(device, static_cast<uint8_t>(input), value);
            return;
        }
        uint16_t object = OBJECT_LOGIC_EXTERNAL_B;
        if (input == 2)
        {
            object = OBJECT_LOGIC_EXTERNAL_A;
        }
        receiveLogicWrite(device, FIRST_LOGIC, object, value);
    }

    /// A logic that sends nothing; its output is read
    LogicSetup readableLogic(const uint8_t operation)
    {
        LogicSetup setup;
        setup.operation = operation;
        setup.sendCondition = LogicCode::SEND_NEVER;
        return setup;
    }

    /// A logic of the first external object that sends whenever the result changes
    LogicSetup externalLogic()
    {
        LogicSetup setup;
        setup.externalA = LogicCode::EXTERNAL_NORMAL;
        return setup;
    }

    struct TableRow
    {
        uint8_t operation;
        unsigned valueA;
        unsigned valueB;
        unsigned expected;
    };

    struct PreallocationRow
    {
        uint8_t mode;
        unsigned atStart;
        unsigned telegram;
        unsigned sentAfter;
    };

    using SetupChange = void (*)(LogicSetup&);
} // namespace

TEST_CASE_METHOD(In2TestFixture, "A logic combines two external objects like AND and OR", "[logic]")
{
    const TableRow row = GENERATE(values<TableRow>({{LogicCode::OPERATION_AND, 0, 0, 0},
                                                    {LogicCode::OPERATION_AND, 0, 1, 0},
                                                    {LogicCode::OPERATION_AND, 1, 0, 0},
                                                    {LogicCode::OPERATION_AND, 1, 1, 1},
                                                    {LogicCode::OPERATION_OR, 0, 0, 0},
                                                    {LogicCode::OPERATION_OR, 0, 1, 1},
                                                    {LogicCode::OPERATION_OR, 1, 0, 1},
                                                    {LogicCode::OPERATION_OR, 1, 1, 1}}));
    ParameterImage image = logicImage();
    LogicSetup setup = readableLogic(row.operation);
    setup.externalA = LogicCode::EXTERNAL_NORMAL;
    setup.externalB = LogicCode::EXTERNAL_NORMAL;
    image.setLogic(FIRST_LOGIC, setup);
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({FIRST_LOGIC}));

    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, row.valueA);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_B, row.valueB);
    CHECK(readOutput(device, FIRST_LOGIC) == row.expected);
}

TEST_CASE_METHOD(In2TestFixture, "Every input of a logic counts as it is or inverted", "[logic]")
{
    const unsigned input = GENERATE(0, 1, 2, 3);
    const bool inverted = GENERATE(false, true);
    const bool value = GENERATE(false, true);
    const uint8_t mode = inputMode(input, inverted);
    ParameterImage image = logicImage();
    image.setLogic(FIRST_LOGIC, withInput(readableLogic(LogicCode::OPERATION_OR), input, mode));
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({FIRST_LOGIC}));

    setInput(device, input, value);
    CHECK(readOutput(device, FIRST_LOGIC) == static_cast<unsigned>(value != inverted));
}

TEST_CASE_METHOD(In2TestFixture, "A logic of all four inputs follows each of them", "[logic]")
{
    const uint8_t operation = GENERATE(LogicCode::OPERATION_AND, LogicCode::OPERATION_OR);
    const unsigned input = GENERATE(0, 1, 2, 3);
    const bool andOperation = operation == LogicCode::OPERATION_AND;
    LogicSetup setup = readableLogic(operation);
    setup.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    setup.contactB = LogicCode::CONTACT_CLOSED_IS_ONE;
    setup.externalA = LogicCode::EXTERNAL_NORMAL;
    setup.externalB = LogicCode::EXTERNAL_NORMAL;
    ParameterImage image = logicImage();
    image.setLogic(FIRST_LOGIC, setup);
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({FIRST_LOGIC}));

    // AND starts with all inputs true, OR with all inputs false; the one input then takes the other value
    for (unsigned other = 0; other < INPUT_COUNT; other++)
    {
        setInput(device, other, andOperation);
    }
    CHECK(readOutput(device, FIRST_LOGIC) == static_cast<unsigned>(andOperation));
    setInput(device, input, !andOperation);
    CHECK(readOutput(device, FIRST_LOGIC) == static_cast<unsigned>(!andOperation));
}

TEST_CASE_METHOD(In2TestFixture, "An input that is off does not count", "[logic]")
{
    const TableRow row =
            GENERATE(values<TableRow>({{LogicCode::OPERATION_AND, 1, 0, 1}, {LogicCode::OPERATION_OR, 0, 1, 0}}));
    LogicSetup setup = externalLogic();
    setup.operation = row.operation;
    setup.sendCondition = LogicCode::SEND_ON_INPUT;
    ParameterImage image = logicImage();
    image.setLogic(FIRST_LOGIC, setup);
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({FIRST_LOGIC}));

    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, row.valueA);
    REQUIRE(outputWrites(device, FIRST_LOGIC).size() == 1);

    // The contact B and the external object B are off: their changes do not send, and their value is not an input
    device.clearSent();
    moveLogicContact(device, 1, true);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_B, row.valueB);
    CHECK(device.sentCount() == 0);
    CHECK(readOutput(device, FIRST_LOGIC) == row.expected);
}

TEST_CASE_METHOD(In2TestFixture, "A logic can invert its output", "[logic]")
{
    const bool value = GENERATE(false, true);
    LogicSetup setup = readableLogic(LogicCode::OPERATION_OR);
    setup.externalA = LogicCode::EXTERNAL_NORMAL;
    setup.invertOutput = true;
    ParameterImage image = logicImage();
    image.setLogic(FIRST_LOGIC, setup);
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({FIRST_LOGIC}));

    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, value);
    CHECK(readOutput(device, FIRST_LOGIC) == static_cast<unsigned>(!value));
}

TEST_CASE_METHOD(In2TestFixture, "The logics 1, 2 and 8 read their own parameters and act on their own output",
                 "[logic]")
{
    LogicSetup first;
    first.operation = LogicCode::OPERATION_AND;
    first.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    first.externalA = LogicCode::EXTERNAL_NORMAL;
    LogicSetup second;
    second.sendCondition = LogicCode::SEND_ON_INPUT;
    second.contactB = LogicCode::CONTACT_CLOSED_IS_ZERO;
    second.valueForZero = 1;
    second.valueForOne = 0;
    LogicSetup eighth;
    eighth.sendCondition = LogicCode::SEND_ONLY_ONE;
    eighth.externalB = LogicCode::EXTERNAL_INVERTED;
    ParameterImage image = logicImage();
    image.setLogic(FIRST_LOGIC, first);
    image.setLogic(SECOND_LOGIC, second);
    image.setLogic(EIGHTH_LOGIC, eighth);
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({FIRST_LOGIC, SECOND_LOGIC, EIGHTH_LOGIC}));

    // The first logic needs the contact A and its external object A
    moveLogicContact(device, 0, true);
    CHECK(device.sentCount() == 0);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{1});
    CHECK(outputWrites(device, SECOND_LOGIC).empty());
    CHECK(outputWrites(device, EIGHTH_LOGIC).empty());

    // The contact B closes: the second logic has the result 0 and sends its value for 0
    moveLogicContact(device, 1, true);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{1});
    CHECK(outputWrites(device, SECOND_LOGIC) == Values{1});
    CHECK(outputWrites(device, EIGHTH_LOGIC).empty());

    // The external object B of the eighth logic is inverted: 1 makes the result 0, which this logic does not send
    receiveLogicWrite(device, EIGHTH_LOGIC, OBJECT_LOGIC_EXTERNAL_B, 1);
    CHECK(outputWrites(device, EIGHTH_LOGIC).empty());
    receiveLogicWrite(device, EIGHTH_LOGIC, OBJECT_LOGIC_EXTERNAL_B, 0);
    CHECK(outputWrites(device, EIGHTH_LOGIC) == Values{1});
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{1});
    CHECK(outputWrites(device, SECOND_LOGIC) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "A contact counts whatever its channel does", "[logic]")
{
    constexpr uint8_t MAIN_TYPE_NOT_USED = 255;
    enum class ChannelKind : uint8_t
    {
        Off,
        Switching,
        Locked,
        Pair
    };
    const ChannelKind kind = GENERATE(ChannelKind::Off, ChannelKind::Switching, ChannelKind::Locked, ChannelKind::Pair);
    ParameterImage image = logicImage();
    LogicSetup setup;
    setup.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    image.setLogic(FIRST_LOGIC, setup);
    if (kind == ChannelKind::Off)
    {
        image.setChannelOctet(0, ChannelOffset::MAIN_TYPE, MAIN_TYPE_NOT_USED);
    }
    else if (kind == ChannelKind::Pair)
    {
        image.setValuePair(Trigger::Closing, {ValueType::ONE_BIT, {1}}, {ValueType::ONE_BIT, {0}});
    }
    else
    {
        image.setSwitch(0, Trigger::Closing, true);
        image.setLock(0, LockBehaviour::NoAction);
    }
    std::vector<GroupObjectSetup> objects = logicObjectsOf({FIRST_LOGIC});
    objects.push_back(groupObject(channelObject(0, OBJECT_SWITCH), FLAGS_COMM_TRANS));
    objects.push_back(groupObject(channelObject(0, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
    In2Device device;
    startLogicDevice(device, image, objects);
    if (kind == ChannelKind::Locked)
    {
        device.receiveWrite(objectAddress(channelObject(0, OBJECT_LOCK)), 1);
    }

    moveLogicContact(device, 0, true);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{1});
    moveLogicContact(device, 0, false);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{1, 0});
}

TEST_CASE_METHOD(In2TestFixture, "Contacts that change in the same pass are evaluated once", "[logic]")
{
    // OR of a contact that is 1 when open and one that is 1 when closed: the result is 1 before and after both
    // change, but 0 if the first one is evaluated alone. Both orders, so each contact is the first one once.
    const bool firstIsInverted = GENERATE(false, true);
    LogicSetup setup;
    setup.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    setup.contactB = LogicCode::CONTACT_CLOSED_IS_ZERO;
    if (firstIsInverted)
    {
        setup.contactA = LogicCode::CONTACT_CLOSED_IS_ZERO;
        setup.contactB = LogicCode::CONTACT_CLOSED_IS_ONE;
    }
    setup.sendCondition = LogicCode::SEND_ON_CHANGE;
    ParameterImage image = logicImage();
    image.setLogic(FIRST_LOGIC, setup);
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({FIRST_LOGIC}));

    device.setContact(0, true);
    device.setContact(1, true);
    device.advance(LOGIC_DEBOUNCE_MS + 3);
    CHECK(outputWrites(device, FIRST_LOGIC).empty());
    CHECK(readOutput(device, FIRST_LOGIC) == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Bounce shorter than the debounce time does not evaluate", "[logic]")
{
    LogicSetup setup;
    setup.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    setup.sendCondition = LogicCode::SEND_ON_INPUT;
    ParameterImage image = logicImage();
    image.setLogic(FIRST_LOGIC, setup);
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({FIRST_LOGIC}));

    device.setContact(0, true);
    device.advance(LOGIC_DEBOUNCE_MS - 2);
    device.setContact(0, false);
    device.advance(LOGIC_DEBOUNCE_MS * 2);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "The first result is formed at the start and not sent", "[logic]")
{
    const PreallocationRow row = GENERATE(values<PreallocationRow>({
            {LogicCode::EXTERNAL_NORMAL, 0, 1, 1},
            {LogicCode::EXTERNAL_INVERTED, 1, 1, 0},
            {LogicCode::EXTERNAL_NORMAL_PREALLOCATED, 1, 0, 0},
            {LogicCode::EXTERNAL_INVERTED_PREALLOCATED, 0, 0, 1},
    }));
    LogicSetup setup;
    setup.externalA = row.mode;
    ParameterImage image = logicImage();
    image.setLogic(FIRST_LOGIC, setup);
    In2Device device;
    device.download(image, logicObjectsOf({FIRST_LOGIC}));
    device.powerUpKeepingSent();
    device.advance(START_DELAY_MS);
    CHECK(device.sentCount() == 0);
    CHECK(readOutput(device, FIRST_LOGIC) == row.atStart);

    // The next change counts, also when the result of the start was 1
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, row.telegram);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{row.sentAfter});
}

TEST_CASE_METHOD(In2TestFixture, "A contact that is closed at the start counts without a change", "[logic]")
{
    LogicSetup setup;
    setup.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    ParameterImage image = logicImage();
    image.setLogic(FIRST_LOGIC, setup);
    In2Device device;
    device.download(image, logicObjectsOf({FIRST_LOGIC}));
    device.setContact(0, true);
    device.powerUpKeepingSent();
    device.advance(LOGIC_DEBOUNCE_MS);
    CHECK(device.sentCount() == 0);
    CHECK(readOutput(device, FIRST_LOGIC) == 1);

    moveLogicContact(device, 0, false);
    CHECK(outputWrites(device, FIRST_LOGIC) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "A telegram during the start-up delay replaces the preallocation and sends nothing",
                 "[logic]")
{
    ParameterImage image = logicImage();
    image.setWord(ParameterOffset::STARTUP_DELAY, START_DELAY_S);
    image.setLogic(FIRST_LOGIC, externalLogic());
    In2Device device;
    device.download(image, logicObjectsOf({FIRST_LOGIC}));
    device.powerUpKeepingSent();
    device.advance(START_DELAY_MS / 2);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    device.advance(START_DELAY_MS);
    CHECK(device.sentCount() == 0);
    CHECK(readOutput(device, FIRST_LOGIC) == 1);
}

TEST_CASE_METHOD(In2TestFixture, "A logic that is silent sends nothing and does not disturb the others", "[logic]")
{
    const SetupChange reason = GENERATE(values<SetupChange>({
            [](LogicSetup& setup) { setup.operation = OPERATION_SEND_VALUE_ON_CONTACT; },
            [](LogicSetup& setup) { setup.operation = LogicCode::OPERATION_OFF; },
            [](LogicSetup& setup) { setup.sendCondition = UNKNOWN_CODE + 1; },
            [](LogicSetup& setup) { setup.contactA = UNKNOWN_CODE; },
            [](LogicSetup& setup) { setup.contactB = UNKNOWN_CODE; },
            [](LogicSetup& setup) { setup.externalA = UNKNOWN_CODE; },
            [](LogicSetup& setup) { setup.externalB = UNKNOWN_CODE; },
            [](LogicSetup& setup)
            {
                setup.contactA = LogicCode::CONTACT_OFF;
                setup.externalA = LogicCode::EXTERNAL_OFF;
            },
    }));
    LogicSetup silent;
    silent.sendCondition = LogicCode::SEND_ON_INPUT;
    silent.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    silent.externalA = LogicCode::EXTERNAL_NORMAL;
    reason(silent);
    LogicSetup working = externalLogic();
    working.sendCondition = LogicCode::SEND_ON_INPUT;
    ParameterImage image = logicImage();
    image.setLogic(FIRST_LOGIC, silent);
    image.setLogic(SECOND_LOGIC, working);
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({FIRST_LOGIC, SECOND_LOGIC}));

    moveLogicContact(device, 0, true);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    receiveLogicWrite(device, SECOND_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    CHECK(device.sentCount() == 1);
    CHECK(outputWrites(device, SECOND_LOGIC) == Values{1});
    CHECK(readOutput(device, FIRST_LOGIC) == 0); // untouched
}

TEST_CASE_METHOD(In2TestFixture, "A new download starts the logics from the beginning", "[logic]")
{
    constexpr uint32_t FIRST_OPERATION = ParameterOffset::LOGICS;
    constexpr uint32_t FIRST_EXTERNAL_A = ParameterOffset::LOGIC_EXTERNALS;
    ParameterImage image = logicImage();
    LogicSetup setup = externalLogic();
    setup.sendCondition = LogicCode::SEND_ON_INPUT;
    image.setLogic(FIRST_LOGIC, setup);
    In2Device device;
    startLogicDevice(device, image, logicObjectsOf({FIRST_LOGIC}));
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    REQUIRE(outputWrites(device, FIRST_LOGIC) == Values{1});

    // The external object A is now inverted: the object is set to the preallocation 0 again, which the logic inverts
    device.stopApplication();
    device.changeParameter(FIRST_EXTERNAL_A, LogicCode::EXTERNAL_INVERTED);
    device.clearSent();
    device.advance(1);
    CHECK(device.sentCount() == 0);
    CHECK(readOutput(device, FIRST_LOGIC) == 1);

    // The logic is off now
    device.stopApplication();
    device.clearSent();
    device.changeParameter(FIRST_OPERATION, LogicCode::OPERATION_OFF);
    device.advance(1);
    receiveLogicWrite(device, FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A, 1);
    CHECK(device.sentCount() == 0);
}

namespace
{
    constexpr uint8_t THIRD_LOGIC = 2;
    constexpr uint8_t FOURTH_LOGIC = 3;
    constexpr uint8_t UNKNOWN_SEND_CONDITION = 4;
    constexpr uint8_t START_OPTIONS_LOGIC = ParameterOffset::START_READ_LOGIC_INPUTS;
    constexpr uint8_t START_OPTIONS_STATUS = ParameterOffset::START_READ_TOGGLE_STATUS;

    /// The number of read requests the device has sent on the group address of the object @p objectNumber
    size_t readCount(const In2Device& device, const uint16_t objectNumber)
    {
        return device.sentCount(objectAddress(objectNumber), APCI_GROUP_VALUE_READ_PDU);
    }

    struct AnswerRow
    {
        uint8_t sendCondition;
        unsigned answer;
        Values expected;
    };
} // namespace

TEST_CASE_METHOD(In2TestFixture, "The start requests every active external object of an active logic once", "[logic]")
{
    LogicSetup both = readableLogic(LogicCode::OPERATION_AND);
    both.externalA = LogicCode::EXTERNAL_NORMAL;
    both.externalB = LogicCode::EXTERNAL_INVERTED_PREALLOCATED;
    LogicSetup onlyB;
    onlyB.externalB = LogicCode::EXTERNAL_NORMAL;
    LogicSetup off = externalLogic();
    off.operation = LogicCode::OPERATION_OFF;
    LogicSetup unknown = externalLogic();
    unknown.sendCondition = UNKNOWN_SEND_CONDITION;
    LogicSetup contactOnly;
    contactOnly.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    ParameterImage image = logicImage();
    image.setOctet(ParameterOffset::START_OPTIONS, START_OPTIONS_LOGIC);
    image.setLogic(FIRST_LOGIC, both);
    image.setLogic(SECOND_LOGIC, onlyB);
    image.setLogic(THIRD_LOGIC, off);
    image.setLogic(FOURTH_LOGIC, unknown);
    image.setLogic(EIGHTH_LOGIC, contactOnly);
    In2Device device;
    device.download(image, logicObjectsOf({FIRST_LOGIC, SECOND_LOGIC, THIRD_LOGIC, FOURTH_LOGIC, EIGHTH_LOGIC}));
    device.powerUpKeepingSent();
    device.advance(START_DELAY_MS);

    CHECK(readCount(device, logicObject(FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A)) == 1);
    CHECK(readCount(device, logicObject(FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_B)) == 1);
    CHECK(readCount(device, logicObject(SECOND_LOGIC, OBJECT_LOGIC_EXTERNAL_A)) == 0);
    CHECK(readCount(device, logicObject(SECOND_LOGIC, OBJECT_LOGIC_EXTERNAL_B)) == 1);
    CHECK(device.sentCount(objectAddress(logicObject(THIRD_LOGIC, OBJECT_LOGIC_EXTERNAL_A)),
                           APCI_GROUP_VALUE_READ_PDU) == 0);
    CHECK(readCount(device, logicObject(FOURTH_LOGIC, OBJECT_LOGIC_EXTERNAL_A)) == 0);
    CHECK(readCount(device, logicObject(EIGHTH_LOGIC, OBJECT_LOGIC_EXTERNAL_A)) == 0);
    CHECK(device.sentCount() == 3);
}

TEST_CASE_METHOD(In2TestFixture, "The two bits of the start options ask for different objects", "[logic]")
{
    const uint8_t options = GENERATE(0, 1, 2, 3);
    ParameterImage image = logicImage();
    image.setOctet(ParameterOffset::START_OPTIONS, options);
    image.setLogic(FIRST_LOGIC, externalLogic());
    image.setToggle(0, Trigger::Closing);
    std::vector<GroupObjectSetup> objects = logicObjectsOf({FIRST_LOGIC});
    objects.push_back(groupObject(channelObject(0, OBJECT_SWITCH), FLAGS_COMM_TRANS));
    objects.push_back(groupObject(channelObject(0, OBJECT_STATUS), FLAGS_WRITE_COMM_TRANS_UPDATE));
    In2Device device;
    device.download(image, objects);
    device.powerUpKeepingSent();
    device.advance(START_DELAY_MS);

    const size_t logicReads = readCount(device, logicObject(FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A));
    const size_t statusReads = readCount(device, channelObject(0, OBJECT_STATUS));
    CHECK(logicReads == ((options & START_OPTIONS_LOGIC) != 0));
    CHECK(statusReads == ((options & START_OPTIONS_STATUS) != 0));
}

TEST_CASE_METHOD(In2TestFixture, "Without an answer the preallocation counts", "[logic]")
{
    LogicSetup setup;
    setup.externalA = LogicCode::EXTERNAL_NORMAL_PREALLOCATED;
    ParameterImage image = logicImage();
    image.setOctet(ParameterOffset::START_OPTIONS, START_OPTIONS_LOGIC);
    image.setLogic(FIRST_LOGIC, setup);
    In2Device device;
    device.download(image, logicObjectsOf({FIRST_LOGIC}));
    device.powerUpKeepingSent();
    device.advance(START_DELAY_MS);
    REQUIRE(readCount(device, logicObject(FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A)) == 1);
    CHECK(outputWrites(device, FIRST_LOGIC).empty());
    CHECK(readOutput(device, FIRST_LOGIC) == 1);
}

TEST_CASE_METHOD(In2TestFixture, "An answer to the request at the start acts like a telegram", "[logic]")
{
    const AnswerRow row = GENERATE(values<AnswerRow>({{LogicCode::SEND_ON_INPUT, 0, {0}},
                                                      {LogicCode::SEND_ON_INPUT, 1, {1}},
                                                      {LogicCode::SEND_ON_CHANGE, 0, {}},
                                                      {LogicCode::SEND_ON_CHANGE, 1, {1}}}));
    LogicSetup setup = externalLogic();
    setup.sendCondition = row.sendCondition;
    ParameterImage image = logicImage();
    image.setOctet(ParameterOffset::START_OPTIONS, START_OPTIONS_LOGIC);
    image.setLogic(FIRST_LOGIC, setup);
    In2Device device;
    device.download(image, logicObjectsOf({FIRST_LOGIC}));
    device.powerUpKeepingSent();
    device.advance(START_DELAY_MS);
    REQUIRE(readCount(device, logicObject(FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A)) == 1);

    device.receiveResponse(objectAddress(logicObject(FIRST_LOGIC, OBJECT_LOGIC_EXTERNAL_A)), row.answer);
    device.advance(1);
    CHECK(outputWrites(device, FIRST_LOGIC) == row.expected);
}
