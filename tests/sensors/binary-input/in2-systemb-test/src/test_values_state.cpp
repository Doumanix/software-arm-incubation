/*
 *  test_values_state.cpp - The function "Values" of one input: send a value for the state of the contact.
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
    constexpr unsigned DEBOUNCE_MS = DEFAULT_DEBOUNCE_TIME_MS;
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    constexpr unsigned SLOW_STEP_MS = 10; //!< the delay and the cycle are checked in steps of 10 ms
    constexpr unsigned TOLERANCE_MS = 25;
    constexpr unsigned DELAY_S = 1;
    constexpr unsigned DELAY_MS = DELAY_S * MILLISECONDS_PER_SECOND;
    constexpr unsigned CYCLE_S = 1;
    constexpr unsigned CYCLE_MS = CYCLE_S * MILLISECONDS_PER_SECOND;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr uint8_t TYPE_NONE = 0;

    using Telegrams = std::vector<std::vector<uint8_t>>;

    const ValueSetup CLOSED_OCTET = {ValueType::ONE_OCTET, {SOME_OCTET}};
    const ValueSetup OPEN_OCTET = {ValueType::ONE_OCTET, {OTHER_OCTET}};

    /// The objects 0 and the lock object 5 of both channels with the flags of the ETS product (the value can be read)
    std::vector<GroupObjectSetup> stateObjects(const uint8_t objectType)
    {
        std::vector<GroupObjectSetup> objects;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            objects.push_back(groupObject(channelObject(channel, OBJECT_VALUE), FLAGS_READ_COMM_TRANS, objectType));
            objects.push_back(groupObject(channelObject(channel, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
        }
        return objects;
    }

    /// Loads @p image without a start-up delay; the contact of @p channel is closed if @p closedAtStart; the telegrams
    /// of the start stay observable
    void startStates(In2Device& device, ParameterImage& image, const std::vector<GroupObjectSetup>& objects,
                     const uint8_t channel = 0, const bool closedAtStart = false)
    {
        image.setWord(ParameterOffset::STARTUP_DELAY, 0);
        device.download(image, objects);
        device.setContact(channel, closedAtStart);
        device.powerUpKeepingSent();
    }

    void lock(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_LOCK)), value);
    }

    Telegrams values(const In2Device& device, const uint8_t channel)
    {
        return device.writtenData(channelObject(channel, OBJECT_VALUE));
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "The closed contact sends its value and the open contact its own", "[values-state]")
{
    const ValueCase valueCase = GENERATE(from_range(valueCases()));
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setValuesByState(channel, valueCase.other, valueCase.setup, SendStateSetup());
    In2Device device;
    startStates(device, image, stateObjects(valueCase.objectType));

    device.moveContact(channel, true);
    CHECK(values(device, channel) == Telegrams{valueCase.other.octets});
    device.moveContact(channel, false);
    CHECK(values(device, channel) == Telegrams{valueCase.other.octets, valueCase.setup.octets});
    device.moveContact(channel, true);
    CHECK(values(device, channel) == Telegrams{valueCase.other.octets, valueCase.setup.octets, valueCase.other.octets});
}

TEST_CASE_METHOD(In2TestFixture, "A value of one bit keeps only its bit, for each state", "[values-state]")
{
    // The octets of the fields have bits above the bit 0: the closed contact sends 3 as 1, the open one 2 as 0
    constexpr uint8_t BOTH_BITS = 3;
    constexpr uint8_t HIGH_BIT = 2;
    ParameterImage image;
    image.setValuesByState(0, {ValueType::ONE_BIT, {BOTH_BITS}}, {ValueType::ONE_BIT, {HIGH_BIT}}, SendStateSetup());
    In2Device device;
    startStates(device, image, stateObjects(BIT_1));

    device.moveContact(0, true);
    device.moveContact(0, false);
    CHECK(values(device, 0) == Telegrams{{1}, {0}});
}

TEST_CASE_METHOD(In2TestFixture, "A send delay holds the value of a state back as the setting says", "[values-state]")
{
    const StateDelay delay = GENERATE(StateDelay::None, StateDelay::Closing, StateDelay::Opening, StateDelay::Both);
    const bool closingDelayed = (delay == StateDelay::Closing) || (delay == StateDelay::Both);
    const bool openingDelayed = (delay == StateDelay::Opening) || (delay == StateDelay::Both);
    SendStateSetup timing;
    timing.delay = delay;
    timing.delaySeconds = DELAY_S;
    ParameterImage image;
    image.setValuesByState(1, CLOSED_OCTET, OPEN_OCTET, timing);
    In2Device device;
    startStates(device, image, stateObjects(BYTE_1));

    device.setContact(1, true);
    device.advance(DEBOUNCE_MS + DELAY_MS - TOLERANCE_MS, SLOW_STEP_MS);
    if (closingDelayed)
    {
        CHECK(device.sentCount() == 0);
    }
    else
    {
        CHECK(values(device, 1) == Telegrams{{SOME_OCTET}});
    }
    device.advance(2 * TOLERANCE_MS, SLOW_STEP_MS);
    CHECK(values(device, 1) == Telegrams{{SOME_OCTET}});

    device.setContact(1, false);
    device.advance(DEBOUNCE_MS + DELAY_MS - TOLERANCE_MS, SLOW_STEP_MS);
    if (openingDelayed)
    {
        CHECK(device.sentCount() == 1);
    }
    else
    {
        CHECK(values(device, 1) == Telegrams{{SOME_OCTET}, {OTHER_OCTET}});
    }
    device.advance(2 * TOLERANCE_MS, SLOW_STEP_MS);
    CHECK(values(device, 1) == Telegrams{{SOME_OCTET}, {OTHER_OCTET}});
}

TEST_CASE_METHOD(In2TestFixture, "The opposite change within the send delay sends nothing", "[values-state]")
{
    SendStateSetup timing;
    timing.delay = StateDelay::Both;
    timing.delaySeconds = DELAY_S;
    ParameterImage image;
    image.setValuesByState(0, CLOSED_OCTET, OPEN_OCTET, timing);
    In2Device device;
    startStates(device, image, stateObjects(BYTE_1));

    device.moveContact(0, true);
    device.moveContact(0, false);
    device.advance(DELAY_MS + TOLERANCE_MS, SLOW_STEP_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Cyclic sending repeats the value of the state the bus knows", "[values-state]")
{
    SendStateSetup timing;
    timing.cycleSeconds = CYCLE_S;
    ParameterImage image;
    image.setValuesByState(0, CLOSED_OCTET, OPEN_OCTET, timing);
    In2Device device;
    startStates(device, image, stateObjects(BYTE_1));

    device.advance(CYCLE_MS + TOLERANCE_MS, SLOW_STEP_MS); // the contact is open from the start
    CHECK(values(device, 0) == Telegrams{{OTHER_OCTET}});
    device.moveContact(0, true);
    device.advance(CYCLE_MS, SLOW_STEP_MS);
    CHECK(values(device, 0) == Telegrams{{OTHER_OCTET}, {SOME_OCTET}, {SOME_OCTET}});
}

TEST_CASE_METHOD(In2TestFixture, "After the start the value of the state is sent as the parameters say",
                 "[values-state]")
{
    const bool closedAtStart = GENERATE(false, true);
    const bool sendClosedAtStart = GENERATE(false, true);
    SendStateSetup timing;
    timing.sendClosedAtStart = sendClosedAtStart;
    timing.sendOpenAtStart = !sendClosedAtStart;
    ParameterImage image;
    image.setValuesByState(1, CLOSED_OCTET, OPEN_OCTET, timing);
    In2Device device;
    startStates(device, image, stateObjects(BYTE_1), 1, closedAtStart);

    device.advance(TOLERANCE_MS, SLOW_STEP_MS);
    if (closedAtStart && sendClosedAtStart)
    {
        CHECK(values(device, 1) == Telegrams{{SOME_OCTET}});
    }
    else if (!closedAtStart && !sendClosedAtStart)
    {
        CHECK(values(device, 1) == Telegrams{{OTHER_OCTET}});
    }
    else
    {
        CHECK(device.sentCount() == 0);
    }
}

TEST_CASE_METHOD(In2TestFixture, "A contact that is closed at the start sends nothing without the parameter",
                 "[values-state]")
{
    ParameterImage image;
    image.setValuesByState(0, CLOSED_OCTET, OPEN_OCTET, SendStateSetup());
    In2Device device;
    startStates(device, image, stateObjects(BYTE_1), 0, true);

    device.advance(DEBOUNCE_MS + TOLERANCE_MS, SLOW_STEP_MS);
    CHECK(device.sentCount() == 0);
    device.moveContact(0, false); // the first change counts
    CHECK(values(device, 0) == Telegrams{{OTHER_OCTET}});
}

TEST_CASE_METHOD(In2TestFixture,
                 "A locked input sends no state, the cycle goes on and the octet of the lock is not read",
                 "[values-state]")
{
    // The octet at the offset of the lock is not an action for this function, whatever the octet says
    const LockBehaviour behaviour = GENERATE(LockBehaviour::NoAction, LockBehaviour::SendClosed,
                                             LockBehaviour::SendOpen, LockBehaviour::NoActionCycleStops);
    SendStateSetup timing;
    timing.cycleSeconds = CYCLE_S;
    ParameterImage image;
    image.setValuesByState(0, CLOSED_OCTET, OPEN_OCTET, timing);
    image.setLock(0, behaviour);
    In2Device device;
    startStates(device, image, stateObjects(BYTE_1));

    device.moveContact(0, true);
    CHECK(values(device, 0) == Telegrams{{SOME_OCTET}});
    lock(device, 0, LOCKED);
    CHECK(values(device, 0) == Telegrams{{SOME_OCTET}}); // no action when the lock begins
    device.moveContact(0, false);
    CHECK(values(device, 0) == Telegrams{{SOME_OCTET}});
    device.advance(CYCLE_MS, SLOW_STEP_MS); // the cycle repeats what the bus knew when the lock began
    CHECK(values(device, 0) == Telegrams{{SOME_OCTET}, {SOME_OCTET}});

    lock(device, 0, RELEASED);
    device.advance(TOLERANCE_MS, SLOW_STEP_MS);
    CHECK(values(device, 0).size() == 2);   // nothing is sent when the lock ends
    device.advance(CYCLE_MS, SLOW_STEP_MS); // the state of the contact counts from then on
    CHECK(values(device, 0) == Telegrams{{SOME_OCTET}, {SOME_OCTET}, {OTHER_OCTET}});
}

TEST_CASE_METHOD(In2TestFixture, "A state needs a type of a value for the closed and for the open contact",
                 "[values-state]")
{
    const uint32_t typeOffset = GENERATE(ChannelOffset::VALUE_TYPE, ChannelOffset::CLOSED_VALUE_TYPE);
    ParameterImage image;
    image.setValuesByState(0, CLOSED_OCTET, OPEN_OCTET, SendStateSetup());
    image.setChannelOctet(0, typeOffset, TYPE_NONE);
    In2Device device;
    startStates(device, image, stateObjects(BYTE_1));

    device.moveContact(0, true);
    device.moveContact(0, false);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A value of a state and an object of another size send nothing", "[values-state]")
{
    const SizeMismatch mismatch = GENERATE(from_range(sizeMismatches()));
    ParameterImage image;
    image.setValuesByState(0, mismatch.setup, mismatch.setup, SendStateSetup());
    In2Device device;
    startStates(device, image, stateObjects(mismatch.objectType));

    device.moveContact(0, true);
    device.moveContact(0, false);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A state input and a values input in the other channel work together",
                 "[values-state]")
{
    ParameterImage image;
    image.setValuesByState(0, CLOSED_OCTET, OPEN_OCTET, SendStateSetup());
    image.setValues(1, ValueEdges::Closing, CLOSED_OCTET);
    In2Device device;
    startStates(device, image, stateObjects(BYTE_1));

    device.moveContact(0, true);
    device.moveContact(1, true);
    device.moveContact(0, false);
    CHECK(values(device, 0) == Telegrams{{SOME_OCTET}, {OTHER_OCTET}});
    CHECK(values(device, 1) == Telegrams{{SOME_OCTET}});
}
