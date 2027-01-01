/*
 *  test_counter.cpp - The function "Counting": impulses, the own debounce time and the 1 bit counter.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_support.h"
#include "in2_device.h"
#include "in2_fixture.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr unsigned RESET = 1;
    constexpr unsigned NO_RESET = 0;
    constexpr unsigned PULSE_TELEGRAM = 1; //!< the threshold that makes the 1 bit counter a pulse telegram
    constexpr unsigned GENERAL_DEBOUNCE_MS = DEFAULT_DEBOUNCE_TIME_MS;
    constexpr unsigned OWN_DEBOUNCE_MS = 10;
    constexpr unsigned BOUNCE_MS = 5; //!< shorter than the own debounce time
    constexpr unsigned BOUNCES = 4;
    constexpr unsigned SHORT_IMPULSE_MS = 15; //!< longer than the own, shorter than the general debounce time
    constexpr unsigned S0_IMPULSE_MS = 30;    //!< the impulse of an S0 output
    constexpr unsigned DELAY_S = 2;
    constexpr unsigned DELAY_MS = DELAY_S * MILLISECONDS_PER_SECOND;
    constexpr unsigned THRESHOLD = 5;
    constexpr uint8_t UNKNOWN_SUB_TYPE = 1;
    constexpr uint8_t UNKNOWN_COUNT_ON = 3;
    constexpr uint8_t UNKNOWN_OBJECT_TYPE = 1;

    using Telegrams = std::vector<std::vector<uint8_t>>;
    using Octets = std::vector<uint8_t>;

    const Octets ON = {1};
    const Octets OFF = {0};

    /// The setup of a 1 bit counter with the threshold @p threshold that sends every @p sendEvery impulses
    CounterSetup bitSetup(const unsigned threshold, const uint16_t sendEvery, const CountOn countOn = CountOn::Closing)
    {
        CounterSetup setup;
        setup.divisor = static_cast<uint16_t>(threshold);
        setup.sendEvery = sendEvery;
        setup.countOn = countOn;
        return setup;
    }

    void startBit(In2Device& device, const uint8_t channel, const CounterSetup& setup)
    {
        ParameterImage image;
        setCounter(image, channel, setup);
        startCounterDevice(device, image, counterObjects(BIT_1));
    }

    Telegrams repeated(const size_t times, const Octets& telegram)
    {
        return Telegrams(times, telegram);
    }

    struct ThresholdCase
    {
        uint16_t sendEvery;
        unsigned impulses;
        Telegrams expected;
    };

    /// Threshold 5: "more than" decides, so the sixth impulse is the first one that is ON
    std::vector<ThresholdCase> thresholdCases()
    {
        return {
                {1, 7, {OFF, OFF, OFF, OFF, OFF, ON, ON}},
                {2, 8, {OFF, OFF, ON, ON}},
        };
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "A counting input counts the contact changes its setting names", "[counter]")
{
    struct CountCase
    {
        CountOn countOn;
        size_t impulses;
    };
    const CountCase countCase =
            GENERATE(CountCase{CountOn::Closing, 1}, CountCase{CountOn::Opening, 1}, CountCase{CountOn::Both, 2});
    In2Device device;
    startBit(device, 0, bitSetup(PULSE_TELEGRAM, 1, countCase.countOn));

    sendImpulses(device, 0, 1);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == repeated(countCase.impulses, ON));
    CHECK(device.sentCount() == countCase.impulses);
}

TEST_CASE_METHOD(In2TestFixture, "An own debounce time counts impulses the general one would not", "[counter]")
{
    ParameterImage image;
    CounterSetup setup = bitSetup(PULSE_TELEGRAM, 1);
    setup.debounceMs = OWN_DEBOUNCE_MS;
    setCounter(image, 0, setup);
    image.setSwitch(1, Trigger::Closing, true);
    image.setOctet(ParameterOffset::DEBOUNCE_TIME, GENERAL_DEBOUNCE_MS);
    In2Device device;
    startCounterDevice(device, image, counterObjects(BIT_1));

    // An impulse of 15 ms: the counting input has it, the switching input with the general debounce time has not
    device.setContact(0, true);
    device.setContact(1, true);
    device.advance(SHORT_IMPULSE_MS);
    device.setContact(0, false);
    device.setContact(1, false);
    device.advance(SHORT_IMPULSE_MS);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == repeated(1, ON));
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)).empty());

    // Bounce shorter than the own time is not counted, an impulse of 30 ms is
    for (unsigned bounce = 0; bounce < BOUNCES; bounce++)
    {
        pulseContact(device, 0, BOUNCE_MS);
    }
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == repeated(1, ON));
    pulseContact(device, 0, S0_IMPULSE_MS);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == repeated(2, ON));

    // The other channel keeps the general debounce time
    pulseContact(device, 1, GENERAL_DEBOUNCE_MS + SHORT_IMPULSE_MS);
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == std::vector<unsigned>{1});
}

TEST_CASE_METHOD(In2TestFixture, "The pulse telegram sends ON every N impulses", "[counter]")
{
    constexpr uint16_t EVERY = 3;
    constexpr unsigned IMPULSES = 7;
    In2Device device;
    startBit(device, 0, bitSetup(PULSE_TELEGRAM, EVERY));

    sendImpulses(device, 0, IMPULSES);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == repeated(IMPULSES / EVERY, ON));
    CHECK(device.sentCount() == IMPULSES / EVERY);
}

TEST_CASE_METHOD(In2TestFixture, "The 1 bit counter is ON with more impulses than the threshold", "[counter]")
{
    const ThresholdCase thresholdCase = GENERATE(from_range(thresholdCases()));
    In2Device device;
    startBit(device, 0, bitSetup(THRESHOLD, thresholdCase.sendEvery));

    sendImpulses(device, 0, thresholdCase.impulses);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == thresholdCase.expected);
}

TEST_CASE_METHOD(In2TestFixture, "Resetting the 1 bit counter starts again with OFF, a 0 does nothing", "[counter]")
{
    constexpr uint16_t EVERY = 2;
    In2Device device;
    startBit(device, 0, bitSetup(THRESHOLD, EVERY));
    sendImpulses(device, 0, THRESHOLD + 1);
    REQUIRE(counterWrites(device, 0, OBJECT_COUNTER) == Telegrams{OFF, OFF, ON});

    writeCounterObject(device, 0, OBJECT_RESET, NO_RESET);
    sendImpulses(device, 0, EVERY);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == Telegrams{OFF, OFF, ON, ON});

    writeCounterObject(device, 0, OBJECT_RESET, RESET);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == Telegrams{OFF, OFF, ON, ON});
    sendImpulses(device, 0, EVERY);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == Telegrams{OFF, OFF, ON, ON, OFF});
}

TEST_CASE_METHOD(In2TestFixture, "The 1 bit counter can be read between two telegrams", "[counter]")
{
    constexpr uint16_t EVERY = 10;
    In2Device device;
    startBit(device, 0, bitSetup(THRESHOLD, EVERY));

    sendImpulses(device, 0, THRESHOLD);
    CHECK(readCounterObject(device, 0, OBJECT_COUNTER) == OFF);
    sendImpulses(device, 0, 1);
    CHECK(readCounterObject(device, 0, OBJECT_COUNTER) == ON);
    writeCounterObject(device, 0, OBJECT_RESET, RESET);
    CHECK(readCounterObject(device, 0, OBJECT_COUNTER) == OFF);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Impulses count in the start-up delay and nothing is sent until it is over",
                 "[counter]")
{
    constexpr unsigned IMPULSES_IN_DELAY = 3;
    ParameterImage image;
    setCounter(image, 0, bitSetup(THRESHOLD - 1, 1));
    image.setWord(ParameterOffset::STARTUP_DELAY, DELAY_S);
    In2Device device;
    device.download(image, counterObjects(BIT_1));
    device.powerUp();

    sendImpulses(device, 0, IMPULSES_IN_DELAY);
    device.advance(DELAY_MS);
    CHECK(device.sentCount() == 0);

    // the fourth impulse is not more than the threshold 4, the fifth is: the first three were counted
    sendImpulses(device, 0, 2);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == Telegrams{OFF, ON});
}

TEST_CASE_METHOD(In2TestFixture, "A locked counter goes on counting and sends nothing when it is released", "[counter]")
{
    constexpr unsigned IMPULSES_LOCKED = 3;
    In2Device device;
    startBit(device, 0, bitSetup(IMPULSES_LOCKED - 1, 1));

    writeCounterObject(device, 0, OBJECT_LOCK, LOCKED);
    sendImpulses(device, 0, IMPULSES_LOCKED);
    CHECK(device.sentCount() == 0);

    writeCounterObject(device, 0, OBJECT_LOCK, RELEASED);
    CHECK(device.sentCount() == 0);
    device.advance(DELAY_MS);
    CHECK(device.sentCount() == 0);

    // the next impulse sends, and it is the fourth one
    sendImpulses(device, 0, 1);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == Telegrams{ON});
}

TEST_CASE_METHOD(In2TestFixture, "Resetting works while the counter is locked", "[counter]")
{
    constexpr unsigned IMPULSES_LOCKED = 3;
    In2Device device;
    startBit(device, 0, bitSetup(IMPULSES_LOCKED - 1, 1));

    writeCounterObject(device, 0, OBJECT_LOCK, LOCKED);
    sendImpulses(device, 0, IMPULSES_LOCKED);
    writeCounterObject(device, 0, OBJECT_RESET, RESET);
    writeCounterObject(device, 0, OBJECT_LOCK, RELEASED);

    sendImpulses(device, 0, 1);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == Telegrams{OFF});
}

TEST_CASE_METHOD(In2TestFixture, "A download or a restart goes on counting where it was", "[counter]")
{
    constexpr unsigned THRESHOLD_TWO = 2;
    constexpr uint8_t NEW_DEBOUNCE_MS = 5; //!< a partial download that has no effect on the count
    const bool download = GENERATE(false, true);
    INFO("partial download: " << download);
    ParameterImage image;
    setCounter(image, 0, bitSetup(THRESHOLD_TWO, 1));
    In2Device device;
    startCounterDevice(device, image, counterObjects(BIT_1));
    sendImpulses(device, 0, THRESHOLD_TWO + 1);
    REQUIRE(counterWrites(device, 0, OBJECT_COUNTER) == Telegrams{OFF, OFF, ON});

    if (download)
    {
        downloadCounterOctet(device, 0, CounterOffset::DEBOUNCE_TIME, NEW_DEBOUNCE_MS);
    }
    device.restartFirmware();
    device.clearSent();
    sendImpulses(device, 0, THRESHOLD_TWO);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == Telegrams{ON, ON});
}

TEST_CASE_METHOD(In2TestFixture, "A wrong setting silences the counter, another channel goes on", "[counter]")
{
    enum class Fault : uint8_t
    {
        SubType,
        CountOn,
        ObjectType,
        SendEvery,
        Pulses,
        Multiplier
    };
    const Fault fault = GENERATE(Fault::SubType, Fault::CountOn, Fault::ObjectType, Fault::SendEvery, Fault::Pulses,
                                 Fault::Multiplier);
    ParameterImage image;
    setCounter(image, 0, bitSetup(PULSE_TELEGRAM, 1));
    setCounter(image, 1, bitSetup(PULSE_TELEGRAM, 1));
    if (fault == Fault::SubType)
    {
        image.setChannelOctet(0, ChannelOffset::SUB_TYPE, UNKNOWN_SUB_TYPE);
    }
    else if (fault == Fault::CountOn)
    {
        image.setChannelOctet(0, CounterOffset::COUNT_ON, UNKNOWN_COUNT_ON);
    }
    else if (fault == Fault::ObjectType)
    {
        image.setChannelOctet(0, CounterOffset::OBJECT_TYPE, UNKNOWN_OBJECT_TYPE);
    }
    else if (fault == Fault::SendEvery)
    {
        image.setChannelWord(0, CounterOffset::SEND_EVERY, 0);
    }
    else if (fault == Fault::Pulses)
    {
        image.setChannelWord(0, CounterOffset::PULSES + 2, 0);
    }
    else
    {
        image.setChannelWord(0, CounterOffset::MULTIPLIER, 0);
    }
    In2Device device;
    startCounterDevice(device, image, counterObjects(BIT_1));

    sendImpulses(device, 0, 1);
    sendImpulses(device, 1, 1);
    CHECK(counterWrites(device, 0, OBJECT_COUNTER).empty());
    CHECK(counterWrites(device, 1, OBJECT_COUNTER) == Telegrams{ON});
}

TEST_CASE_METHOD(In2TestFixture, "The logic sees the contact of a counting input with its own debounce time",
                 "[counter]")
{
    constexpr uint8_t LOGIC = 0;
    ParameterImage image;
    setCounter(image, 0, bitSetup(PULSE_TELEGRAM, 1));
    image.setOctet(ParameterOffset::DEBOUNCE_TIME, GENERAL_DEBOUNCE_MS);
    LogicSetup logic;
    logic.operation = LogicCode::OPERATION_OR;
    logic.sendCondition = LogicCode::SEND_ON_CHANGE;
    logic.contactA = LogicCode::CONTACT_CLOSED_IS_ONE;
    image.setLogic(LOGIC, logic);
    std::vector<GroupObjectSetup> objects = counterObjects(BIT_1);
    const std::vector<GroupObjectSetup> logicObjectList = logicObjects(LOGIC);
    objects.insert(objects.end(), logicObjectList.begin(), logicObjectList.end());
    In2Device device;
    startCounterDevice(device, image, objects);

    // 15 ms are an impulse for the counter and a closed contact for the logic, though the general time is 30 ms
    sendImpulses(device, 0, 1);
    CHECK(device.written(logicObject(LOGIC, OBJECT_LOGIC_OUTPUT)) == std::vector<unsigned>{1, 0});
    CHECK(counterWrites(device, 0, OBJECT_COUNTER) == Telegrams{ON});
}
