/*
 *  test_counter_state.cpp - The function "Counting": cyclic sending, start, lock, download and silent settings.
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
    constexpr uint16_t NEVER = 1000; //!< N that the tests do not reach
    constexpr uint16_t CYCLE_S = 3;
    constexpr unsigned CYCLE_MS = CYCLE_S * MILLISECONDS_PER_SECOND;
    constexpr unsigned MARGIN_MS = 100;
    constexpr unsigned DELAY_S = 2;
    constexpr unsigned DELAY_MS = DELAY_S * MILLISECONDS_PER_SECOND;
    constexpr uint8_t CHANNEL = 0;
    constexpr uint8_t OTHER_CHANNEL = 1;
    constexpr uint16_t PULSE_TELEGRAM = 1;
    constexpr uint16_t THRESHOLD = 5;

    using Telegrams = std::vector<std::vector<uint8_t>>;
    using Octets = std::vector<uint8_t>;

    CounterSetup meterSetup(const uint16_t cycleSeconds)
    {
        CounterSetup setup;
        setup.type = CounterType::FOUR_OCTETS_UNSIGNED;
        setup.sendEvery = NEVER;
        setup.cycleSeconds = cycleSeconds;
        return setup;
    }

    CounterSetup bitSetup(const uint16_t threshold, const uint16_t cycleSeconds)
    {
        CounterSetup setup;
        setup.divisor = threshold;
        setup.sendEvery = NEVER;
        setup.cycleSeconds = cycleSeconds;
        return setup;
    }

    void startCounter(In2Device& device, const CounterSetup& setup, const uint8_t objectType)
    {
        ParameterImage image;
        setCounter(image, CHANNEL, setup);
        startCounterDevice(device, image, counterObjects(objectType));
    }

    Octets meter(const uint8_t value)
    {
        return {0x00, 0x00, 0x00, value};
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Cyclic sending repeats the meter reading, whatever N says", "[counter]")
{
    constexpr unsigned IMPULSES = 2;
    const bool cyclic = GENERATE(false, true);
    In2Device device;
    uint16_t cycleSeconds = 0;
    if (cyclic)
    {
        cycleSeconds = CYCLE_S;
    }
    startCounter(device, meterSetup(cycleSeconds), BYTE_4);

    device.advance(CYCLE_MS + MARGIN_MS);
    sendImpulses(device, CHANNEL, IMPULSES);
    device.advance(CYCLE_MS);
    if (cyclic)
    {
        CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{meter(0), meter(IMPULSES)});
    }
    else
    {
        CHECK(device.sentCount() == 0);
    }
}

TEST_CASE_METHOD(In2TestFixture, "Cyclic sending of the 1 bit counter repeats its state, not the pulse telegram",
                 "[counter]")
{
    constexpr unsigned IMPULSES = 6;
    const uint16_t threshold = GENERATE(THRESHOLD, PULSE_TELEGRAM);
    In2Device device;
    startCounter(device, bitSetup(threshold, CYCLE_S), BIT_1);

    device.advance(CYCLE_MS + MARGIN_MS);
    sendImpulses(device, CHANNEL, IMPULSES);
    device.advance(CYCLE_MS);
    if (threshold == THRESHOLD)
    {
        CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{{0}, {1}});
    }
    else
    {
        CHECK(device.sentCount() == 0);
    }
}

TEST_CASE_METHOD(In2TestFixture, "The cycle starts when the start-up delay is over", "[counter]")
{
    ParameterImage image;
    setCounter(image, CHANNEL, meterSetup(CYCLE_S));
    image.setWord(ParameterOffset::STARTUP_DELAY, DELAY_S);
    In2Device device;
    device.download(image, counterObjects(BYTE_4));
    device.powerUp();

    device.advance(DELAY_MS + CYCLE_MS - MARGIN_MS);
    CHECK(device.sentCount() == 0);
    device.advance(2 * MARGIN_MS);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{meter(0)});
}

TEST_CASE_METHOD(In2TestFixture, "Impulses of the start-up delay are in the meter reading, nothing is sent",
                 "[counter]")
{
    constexpr unsigned IMPULSES = 3;
    CounterSetup setup = meterSetup(0);
    setup.sendEvery = 1;
    ParameterImage image;
    setCounter(image, CHANNEL, setup);
    image.setWord(ParameterOffset::STARTUP_DELAY, DELAY_S);
    In2Device device;
    device.download(image, counterObjects(BYTE_4));
    device.powerUp();

    sendImpulses(device, CHANNEL, IMPULSES);
    device.advance(DELAY_MS);
    CHECK(device.sentCount() == 0);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES));
}

TEST_CASE_METHOD(In2TestFixture, "A locked meter counts, the cycle sends nothing, and it goes on after the release",
                 "[counter]")
{
    constexpr unsigned IMPULSES = 2;
    In2Device device;
    startCounter(device, meterSetup(CYCLE_S), BYTE_4);

    writeCounterObject(device, CHANNEL, OBJECT_LOCK, LOCKED);
    sendImpulses(device, CHANNEL, IMPULSES);
    device.advance(2 * CYCLE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);

    writeCounterObject(device, CHANNEL, OBJECT_LOCK, RELEASED);
    CHECK(device.sentCount() == 0);
    device.advance(CYCLE_MS);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{meter(IMPULSES)});
}

TEST_CASE_METHOD(In2TestFixture, "A locked meter sends nothing at the N-th impulse and the next N-th impulse sends",
                 "[counter]")
{
    constexpr uint16_t EVERY = 2;
    CounterSetup setup;
    setup.type = CounterType::FOUR_OCTETS_UNSIGNED;
    setup.sendEvery = EVERY;
    In2Device device;
    startCounter(device, setup, BYTE_4);

    writeCounterObject(device, CHANNEL, OBJECT_LOCK, LOCKED);
    sendImpulses(device, CHANNEL, EVERY + 1);
    writeCounterObject(device, CHANNEL, OBJECT_LOCK, RELEASED);
    CHECK(device.sentCount() == 0);

    // the impulse 2 (N) was locked and sent nothing, the impulse 4 is the next N-th impulse and sends
    sendImpulses(device, CHANNEL, 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{meter(EVERY + EVERY)});
}

TEST_CASE_METHOD(In2TestFixture, "A download or a restart keeps the meter", "[counter]")
{
    constexpr unsigned IMPULSES = 5;
    constexpr uint8_t NEW_DEBOUNCE_MS = 5; //!< a partial download that has no effect on the count
    const bool download = GENERATE(false, true);
    ParameterImage image;
    setCounter(image, CHANNEL, meterSetup(0));
    In2Device device;
    startCounterDevice(device, image, counterObjects(BYTE_4));
    sendImpulses(device, CHANNEL, IMPULSES);
    REQUIRE(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES));

    if (download)
    {
        downloadCounterOctet(device, CHANNEL, CounterOffset::DEBOUNCE_TIME, NEW_DEBOUNCE_MS);
    }
    device.restartFirmware();
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES));
}

TEST_CASE_METHOD(In2TestFixture, "A wrong setting silences the meter, another channel goes on", "[counter]")
{
    constexpr uint8_t UNKNOWN_TYPE = 1;
    const bool unknownType = GENERATE(false, true);
    CounterSetup setup = meterSetup(0);
    setup.sendEvery = 1;
    ParameterImage image;
    setCounter(image, CHANNEL, setup);
    setCounter(image, OTHER_CHANNEL, setup);
    if (unknownType)
    {
        image.setChannelOctet(CHANNEL, CounterOffset::OBJECT_TYPE, UNKNOWN_TYPE);
    }
    else
    {
        image.setChannelWord(CHANNEL, CounterOffset::DIVISOR, 0);
    }
    In2Device device;
    startCounterDevice(device, image, counterObjects(BYTE_4));

    sendImpulses(device, CHANNEL, 1);
    sendImpulses(device, OTHER_CHANNEL, 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).empty());
    CHECK(counterWrites(device, OTHER_CHANNEL, OBJECT_COUNTER) == Telegrams{meter(1)});
}

TEST_CASE_METHOD(In2TestFixture, "A group object of another size than the reading sends nothing", "[counter]")
{
    CounterSetup setup = meterSetup(0);
    setup.sendEvery = 1;
    ParameterImage image;
    setCounter(image, CHANNEL, setup);
    setCounter(image, OTHER_CHANNEL, setup);
    std::vector<GroupObjectSetup> objects = counterObjects(BYTE_4);
    objects.front() = groupObject(channelObject(CHANNEL, OBJECT_COUNTER), FLAGS_READ_COMM_TRANS, BYTE_2);
    In2Device device;
    startCounterDevice(device, image, objects);

    sendImpulses(device, CHANNEL, 1);
    sendImpulses(device, OTHER_CHANNEL, 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).empty());
    CHECK(counterWrites(device, OTHER_CHANNEL, OBJECT_COUNTER) == Telegrams{meter(1)});
}
