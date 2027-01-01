/*
 *  test_counter_rate.cpp - The function "Counting": the momentary value (power, flow).
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_support.h"
#include "in2_device.h"
#include "in2_fixture.h"

#include <sblib/timer.h>

#include <algorithm>
#include <cstring>

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr unsigned RESET = 1;
    constexpr uint8_t CHANNEL = 0;
    constexpr uint16_t NEVER = 1000;           //!< N that the tests do not reach
    constexpr uint32_t PULSES_PER_UNIT = 1000; //!< per kWh or per cubic metre
    constexpr uint16_t WINDOW_S = 10;          //!< the momentary value is calculated every 10 s
    constexpr unsigned WINDOW_MS = WINDOW_S * MILLISECONDS_PER_SECOND;
    constexpr uint8_t PERCENT = 10;
    constexpr unsigned STEADY_MS = 1000; //!< one impulse per second
    constexpr unsigned STEADY_IMPULSES = 25;
    constexpr unsigned OWN_DEBOUNCE_MS = 10;
    constexpr unsigned COARSE_STEP_MS = 100;
    constexpr float POWER_OF_STEADY = 3600.0f; //!< 1 impulse per second with 1000 impulses per kWh, in W
    constexpr float TOLERANCE = 0.01f;
    constexpr uint64_t PAUSE_11_MIN_MS = 11ULL * 60 * MILLISECONDS_PER_SECOND;
    constexpr uint64_t PAUSE_OVER_OVERFLOW_MS = (1ULL << 32) + 10 * MILLISECONDS_PER_SECOND; //!< more than 49.7 days
    constexpr unsigned BELOW_MS = 910; //!< impulses 9.89 % closer than at 1000 ms
    constexpr unsigned ABOVE_MS = 909; //!< 10.01 % closer

    using Telegrams = std::vector<std::vector<uint8_t>>;
    using Octets = std::vector<uint8_t>;

    const Octets ZERO_4 = {0x00, 0x00, 0x00, 0x00};
    const Octets WATT_3600 = {0x45, 0x61, 0x00, 0x00}; //!< 3600.0f

    CounterSetup meterSetup(const uint16_t sendEvery)
    {
        CounterSetup setup;
        setup.type = CounterType::FOUR_OCTETS_UNSIGNED;
        setup.pulses = PULSES_PER_UNIT;
        setup.sendEvery = sendEvery;
        return setup;
    }

    /// Power in W as DPT 14: the impulses per hour times 1000 and divided by the 1000 impulses per kWh
    MomentarySetup wattSetup()
    {
        MomentarySetup setup;
        setup.type = CounterType::FOUR_OCTETS_FLOAT;
        setup.multiplier = 1000;
        setup.divisor = 1;
        setup.refreshSeconds = WINDOW_S;
        setup.changePercent = PERCENT;
        return setup;
    }

    void startRate(In2Device& device, const CounterSetup& counter, const MomentarySetup& momentary,
                   const uint8_t momentaryObjectType)
    {
        ParameterImage image;
        setCounter(image, CHANNEL, counter);
        setMomentary(image, CHANNEL, momentary);
        startCounterDevice(device, image, counterObjects(BYTE_4, momentaryObjectType));
    }

    void startWatt(In2Device& device)
    {
        startRate(device, meterSetup(NEVER), wattSetup(), BYTE_4);
    }

    /// The contact changes and stays for @p lastingMs: the application sees it after 1 ms and the debounce time is over
    /// 10 ms later, so every edge has the same offset from the change and the time between edges is exact; the rest
    /// of the time passes in coarse steps
    void holdContact(In2Device& device, const bool closed, const unsigned lastingMs)
    {
        device.setContact(CHANNEL, closed);
        device.advance(1);
        device.advance(OWN_DEBOUNCE_MS, OWN_DEBOUNCE_MS);
        device.advance(lastingMs - 1 - OWN_DEBOUNCE_MS, COARSE_STEP_MS);
    }

    /// @p count impulses, the contact closes every @p spacingMs milliseconds
    void steadyImpulses(In2Device& device, const unsigned spacingMs, const unsigned count)
    {
        for (unsigned impulse = 0; impulse < count; impulse++)
        {
            holdContact(device, true, spacingMs / 2);
            holdContact(device, false, spacingMs - spacingMs / 2);
        }
    }

    float asFloat(const Octets& telegram)
    {
        uint32_t bits = 0;
        for (const uint8_t octet: telegram)
        {
            bits = (bits << 8) | octet;
        }
        float value = 0;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    Telegrams momentaryWrites(const In2Device& device)
    {
        return counterWrites(device, CHANNEL, OBJECT_MOMENTARY);
    }

    struct UnitCase
    {
        MomentarySetup setup;
        uint8_t objectType;
        Octets value; //!< for 1 impulse per second and 1000 impulses per unit
    };

    MomentarySetup momentary(const uint8_t type, const uint16_t multiplier, const uint16_t divisor)
    {
        MomentarySetup setup;
        setup.type = type;
        setup.multiplier = multiplier;
        setup.divisor = divisor;
        setup.refreshSeconds = WINDOW_S;
        setup.changePercent = PERCENT;
        return setup;
    }

    /// 3.6 kW or m3/h: W, kW, l/h (DPT 9, resolution of the mantissa), m3/h as a whole number, m3/s (divisor 3600)
    std::vector<UnitCase> unitCases()
    {
        return {
                {momentary(CounterType::FOUR_OCTETS_FLOAT, 1000, 1), BYTE_4, WATT_3600},
                {momentary(CounterType::TWO_OCTETS_FLOAT, 1, 1), BYTE_2, {0x01, 0x68}},
                {momentary(CounterType::TWO_OCTETS_FLOAT, 1000, 1), BYTE_2, {0x45, 0x7E}},
                {momentary(CounterType::FOUR_OCTETS_SIGNED, 1, 1), BYTE_4, {0x00, 0x00, 0x00, 0x03}},
                {momentary(CounterType::FOUR_OCTETS_FLOAT, 1, 3600), BYTE_4, {0x3A, 0x83, 0x12, 0x6F}},
        };
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "The momentary value of steady impulses, in every unit", "[counter-rate]")
{
    const UnitCase unitCase = GENERATE(from_range(unitCases()));
    In2Device device;
    startRate(device, meterSetup(NEVER), unitCase.setup, unitCase.objectType);

    steadyImpulses(device, STEADY_MS, STEADY_IMPULSES);
    CHECK(momentaryWrites(device) == Telegrams{unitCase.value});
    CHECK(readCounterObject(device, CHANNEL, OBJECT_MOMENTARY) == unitCase.value);
}

TEST_CASE_METHOD(In2TestFixture, "Before the second impulse the momentary value is 0", "[counter-rate]")
{
    In2Device device;
    startWatt(device);

    steadyImpulses(device, STEADY_MS, 1);
    device.advance(2 * WINDOW_MS, COARSE_STEP_MS);
    CHECK(device.sentCount() == 0);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_MOMENTARY) == ZERO_4);
}

TEST_CASE_METHOD(In2TestFixture, "Without impulses the momentary value falls, after 10 minutes it is 0",
                 "[counter-rate]")
{
    constexpr unsigned IDLE_MS = 10 * 60 * MILLISECONDS_PER_SECOND;
    In2Device device;
    startWatt(device);
    const unsigned startMs = millis();
    steadyImpulses(device, STEADY_MS, STEADY_IMPULSES);
    REQUIRE(momentaryWrites(device) == Telegrams{WATT_3600});
    const unsigned lastImpulseMs = millis() - STEADY_MS + 1 + OWN_DEBOUNCE_MS; // the edge comes 11 ms after the change

    // the window of the last impulse still has impulses, the next one has none: one impulse since the last one
    const unsigned lastWindowEndMs = startMs + ((lastImpulseMs - startMs) / WINDOW_MS + 1) * WINDOW_MS;
    const unsigned windowEndMs = lastWindowEndMs + WINDOW_MS;
    device.advance(windowEndMs - millis() + WINDOW_MS / 2, COARSE_STEP_MS);
    REQUIRE(momentaryWrites(device).size() == 2);
    const float expected = 3600.0f * static_cast<float>(STEADY_MS) / static_cast<float>(windowEndMs - lastImpulseMs);
    CHECK(asFloat(momentaryWrites(device).back()) == Approx(expected).epsilon(TOLERANCE));

    // and it goes on falling until the last impulse is more than 10 minutes back
    device.advance(IDLE_MS + 2 * WINDOW_MS, COARSE_STEP_MS);
    const Telegrams telegrams = momentaryWrites(device);
    float previous = POWER_OF_STEADY;
    for (const Octets& telegram: telegrams)
    {
        CHECK(asFloat(telegram) <= previous);
        previous = asFloat(telegram);
    }
    CHECK(telegrams.back() == ZERO_4);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_MOMENTARY) == ZERO_4);
}

TEST_CASE_METHOD(In2TestFixture, "After a long pause the first impulse gives no value, the second one does",
                 "[counter-rate]")
{
    constexpr unsigned SPACING_MS = 15 * MILLISECONDS_PER_SECOND;
    constexpr unsigned BIG_STEP_MS = 1U << 24;
    constexpr uint64_t CHUNK_MS = 1ULL << 30;
    const Octets watt240 = {0x43, 0x70, 0x00, 0x00}; // 3600 W per impulse per second, one impulse in 15 s
    const uint64_t pauseMs = GENERATE(PAUSE_11_MIN_MS, PAUSE_OVER_OVERFLOW_MS);
    In2Device device;
    startWatt(device);
    steadyImpulses(device, STEADY_MS, STEADY_IMPULSES);
    REQUIRE(momentaryWrites(device) == Telegrams{WATT_3600});

    // the window of the last impulses is calculated first, then the pause passes in big steps; the value falls to 0
    device.advance(2 * WINDOW_MS, WINDOW_MS);
    for (uint64_t passed = 0; passed < pauseMs; passed += CHUNK_MS)
    {
        device.advance(static_cast<unsigned>(std::min(CHUNK_MS, pauseMs - passed)), BIG_STEP_MS);
    }
    const size_t telegramsBefore = momentaryWrites(device).size();
    REQUIRE(momentaryWrites(device).back() == ZERO_4);

    // the first impulse after the pause has nothing before it: no value, no telegram
    steadyImpulses(device, SPACING_MS, 1);
    CHECK(momentaryWrites(device).size() == telegramsBefore);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_MOMENTARY) == ZERO_4);

    // the read has cleared the record of the telegrams, so the second one is the only one from now on
    // the second one gives the value of the distance between the two
    steadyImpulses(device, SPACING_MS, 1);
    device.advance(2 * WINDOW_MS, COARSE_STEP_MS);
    // (with no more impulses it falls again in the windows after that)
    REQUIRE_FALSE(momentaryWrites(device).empty());
    CHECK(momentaryWrites(device).front() == watt240);
}

TEST_CASE_METHOD(In2TestFixture, "A change below the percentage sends nothing, one above it sends", "[counter-rate]")
{
    constexpr unsigned IMPULSES = 40;
    const unsigned spacingMs = GENERATE(BELOW_MS, ABOVE_MS);
    In2Device device;
    startWatt(device);
    steadyImpulses(device, STEADY_MS, STEADY_IMPULSES);
    REQUIRE(momentaryWrites(device) == Telegrams{WATT_3600});

    steadyImpulses(device, spacingMs, IMPULSES);
    if (spacingMs == BELOW_MS)
    {
        CHECK(momentaryWrites(device).size() == 1);
    }
    else
    {
        REQUIRE(momentaryWrites(device).size() == 2);
        const float expected = POWER_OF_STEADY * static_cast<float>(STEADY_MS) / static_cast<float>(ABOVE_MS);
        CHECK(asFloat(momentaryWrites(device).back()) == Approx(expected).epsilon(TOLERANCE / 10));
    }
}

TEST_CASE_METHOD(In2TestFixture, "Setting and resetting the meter reading do not change the momentary value",
                 "[counter-rate]")
{
    In2Device device;
    startRate(device, meterSetup(NEVER), wattSetup(), BYTE_4);
    steadyImpulses(device, STEADY_MS, STEADY_IMPULSES);
    REQUIRE(momentaryWrites(device) == Telegrams{WATT_3600});

    writeCounterData(device, CHANNEL, OBJECT_COUNTER, {0x00, 0x00, 0x00, 0x64});
    steadyImpulses(device, STEADY_MS, STEADY_IMPULSES);
    writeCounterObject(device, CHANNEL, OBJECT_RESET, RESET);
    steadyImpulses(device, STEADY_MS, STEADY_IMPULSES);
    CHECK(momentaryWrites(device) == Telegrams{WATT_3600});
    CHECK(readCounterObject(device, CHANNEL, OBJECT_MOMENTARY) == WATT_3600);
}

TEST_CASE_METHOD(In2TestFixture, "The overflow of the millisecond counter does not change the momentary value",
                 "[counter-rate]")
{
    constexpr unsigned BEFORE_OVERFLOW_MS = 12 * MILLISECONDS_PER_SECOND;
    constexpr unsigned IMPULSES = 35;
    In2Device device;
    setMillis(0xFFFFFFFFU - BEFORE_OVERFLOW_MS);
    startWatt(device);

    steadyImpulses(device, STEADY_MS, IMPULSES);
    REQUIRE(millis() < BEFORE_OVERFLOW_MS * 4); // the counter has overflowed
    CHECK(momentaryWrites(device) == Telegrams{WATT_3600});
}

TEST_CASE_METHOD(In2TestFixture, "Cyclic sending sends the meter reading and the momentary value", "[counter-rate]")
{
    constexpr uint16_t CYCLE_S = 20;
    constexpr unsigned RUN_MS = 45 * MILLISECONDS_PER_SECOND;
    CounterSetup counter = meterSetup(NEVER);
    counter.cycleSeconds = CYCLE_S;
    In2Device device;
    startRate(device, counter, wattSetup(), BYTE_4);

    steadyImpulses(device, STEADY_MS, RUN_MS / STEADY_MS);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).size() == 2);
    CHECK(momentaryWrites(device) == Telegrams(3, WATT_3600)); // the first window and both cycles
}

TEST_CASE_METHOD(In2TestFixture, "A locked counter sends no momentary value, the next window after the release does",
                 "[counter-rate]")
{
    constexpr unsigned LOCK_AFTER_MS = 5 * MILLISECONDS_PER_SECOND;
    In2Device device;
    startWatt(device);

    steadyImpulses(device, STEADY_MS, LOCK_AFTER_MS / STEADY_MS);
    writeCounterObject(device, CHANNEL, OBJECT_LOCK, LOCKED);
    steadyImpulses(device, STEADY_MS, 7);
    writeCounterObject(device, CHANNEL, OBJECT_LOCK, RELEASED);
    CHECK(device.sentCount() == 0);
    steadyImpulses(device, STEADY_MS, 3);
    CHECK(device.sentCount() == 0);

    steadyImpulses(device, STEADY_MS, 10);
    CHECK(momentaryWrites(device) == Telegrams{WATT_3600});
}

TEST_CASE_METHOD(In2TestFixture, "A wrong setting of the momentary value silences only it", "[counter-rate]")
{
    enum class Fault : uint8_t
    {
        Type,
        Multiplier,
        Divisor,
        RefreshTime,
        ObjectSize
    };
    constexpr uint8_t UNKNOWN_TYPE = 1;
    constexpr uint16_t EVERY = 5;
    const Fault fault = GENERATE(Fault::Type, Fault::Multiplier, Fault::Divisor, Fault::RefreshTime, Fault::ObjectSize);
    ParameterImage image;
    setCounter(image, CHANNEL, meterSetup(EVERY));
    setMomentary(image, CHANNEL, wattSetup());
    uint8_t objectType = BYTE_4;
    if (fault == Fault::Type)
    {
        image.setChannelOctet(CHANNEL, CounterOffset::MOMENTARY_TYPE, UNKNOWN_TYPE);
    }
    else if (fault == Fault::Multiplier)
    {
        image.setChannelWord(CHANNEL, CounterOffset::MOMENTARY_MULTIPLIER, 0);
    }
    else if (fault == Fault::Divisor)
    {
        image.setChannelWord(CHANNEL, CounterOffset::MOMENTARY_DIVISOR, 0);
    }
    else if (fault == Fault::RefreshTime)
    {
        image.setChannelWord(CHANNEL, CounterOffset::REFRESH_TIME, 0);
    }
    else
    {
        objectType = BYTE_2; // the setting needs 4 octets
    }
    In2Device device;
    startCounterDevice(device, image, counterObjects(BYTE_4, objectType));

    steadyImpulses(device, STEADY_MS, STEADY_IMPULSES);
    CHECK(momentaryWrites(device).empty());
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).size() == STEADY_IMPULSES / EVERY);
}
