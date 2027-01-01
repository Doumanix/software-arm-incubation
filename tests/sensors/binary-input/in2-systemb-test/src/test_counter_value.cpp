/*
 *  test_counter_value.cpp - The function "Counting": the meter reading, setting and resetting it.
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
    constexpr unsigned RESET = 1;
    constexpr uint16_t NEVER = 1000; //!< N that the tests do not reach: the object is only read
    constexpr uint8_t CHANNEL = 0;

    using Telegrams = std::vector<std::vector<uint8_t>>;
    using Octets = std::vector<uint8_t>;

    /// What the ETS writes for a meter that counts every impulse: @p code names the type of the reading
    CounterSetup meterSetup(const uint8_t code, const uint32_t pulses, const uint16_t sendEvery)
    {
        CounterSetup setup;
        setup.type = code;
        setup.pulses = pulses;
        setup.sendEvery = sendEvery;
        return setup;
    }

    void startMeter(In2Device& device, const CounterSetup& setup, const uint8_t objectType)
    {
        ParameterImage image;
        setCounter(image, CHANNEL, setup);
        startCounterDevice(device, image, counterObjects(objectType));
    }

    struct TypeCase
    {
        uint8_t code;
        uint8_t objectType;
        Octets reading; //!< the reading after 3 impulses with 2 impulses per unit: 1.5
    };

    /// The types of the reading and 1.5 as they go on the bus (DPT 9: 150 * 0.01, DPT 14: 3FC00000h)
    std::vector<TypeCase> typeCases()
    {
        return {
                {CounterType::ONE_OCTET, BYTE_1, {0x01}},
                {CounterType::TWO_OCTETS_UNSIGNED, BYTE_2, {0x00, 0x01}},
                {CounterType::TWO_OCTETS_SIGNED, BYTE_2, {0x00, 0x01}},
                {CounterType::TWO_OCTETS_FLOAT, BYTE_2, {0x00, 0x96}},
                {CounterType::FOUR_OCTETS_UNSIGNED, BYTE_4, {0x00, 0x00, 0x00, 0x01}},
                {CounterType::FOUR_OCTETS_SIGNED, BYTE_4, {0x00, 0x00, 0x00, 0x01}},
                {CounterType::FOUR_OCTETS_FLOAT, BYTE_4, {0x3F, 0xC0, 0x00, 0x00}},
        };
    }

    struct FractionCase
    {
        uint8_t code;
        uint8_t objectType;
        Octets reading; //!< 100 impulses at 3 impulses per unit: 33.33...
    };

    std::vector<FractionCase> fractionCases()
    {
        return {
                {CounterType::FOUR_OCTETS_UNSIGNED, BYTE_4, {0x00, 0x00, 0x00, 0x21}}, // cut off: 33
                {CounterType::TWO_OCTETS_FLOAT, BYTE_2, {0x0E, 0x83}},                 // 3333 * 0.01 to 1667 * 2 * 0.01
                {CounterType::FOUR_OCTETS_FLOAT, BYTE_4, {0x42, 0x05, 0x55, 0x55}},    // 33.333332
        };
    }

    struct LimitCase
    {
        uint8_t code;
        uint8_t objectType;
        uint16_t multiplier;
        unsigned impulses; //!< enough impulses to pass the greatest value
        Octets greatest;
        Octets oneImpulse; //!< the reading after one impulse, for a counter that was reset
    };

    /// The greatest value of the types of 1 and 2 octets (DPT 9: 7FFEh, as 7FFFh means "invalid")
    std::vector<LimitCase> limitCases()
    {
        return {
                {CounterType::ONE_OCTET, BYTE_1, 100, 3, {0xFF}, {0x64}},
                {CounterType::TWO_OCTETS_UNSIGNED, BYTE_2, 2000, 40, {0xFF, 0xFF}, {0x07, 0xD0}},
                {CounterType::TWO_OCTETS_SIGNED, BYTE_2, 2000, 20, {0x7F, 0xFF}, {0x07, 0xD0}},
                {CounterType::TWO_OCTETS_FLOAT, BYTE_2, 65535, 11, {0x7F, 0xFE}, {0x66, 0x40}},
        };
    }

    struct SetCase
    {
        uint8_t code;
        uint8_t objectType;
        Octets value;
        Octets next; //!< the reading after the next impulse
    };

    /// With 4 impulses per unit an impulse is 0.25; whole numbers need 1 impulse per unit
    std::vector<SetCase> setCases()
    {
        return {
                {CounterType::ONE_OCTET, BYTE_1, {0xC8}, {0xC9}},
                {CounterType::TWO_OCTETS_UNSIGNED, BYTE_2, {0x12, 0x34}, {0x12, 0x35}},
                {CounterType::TWO_OCTETS_SIGNED, BYTE_2, {0xFF, 0xFB}, {0xFF, 0xFC}},
                {CounterType::FOUR_OCTETS_UNSIGNED, BYTE_4, {0xFF, 0xFF, 0xFF, 0xF0}, {0xFF, 0xFF, 0xFF, 0xF1}},
                {CounterType::FOUR_OCTETS_SIGNED, BYTE_4, {0xFF, 0xFF, 0xFF, 0xFB}, {0xFF, 0xFF, 0xFF, 0xFC}},
                {CounterType::TWO_OCTETS_FLOAT, BYTE_2, {0x04, 0xE2}, {0x04, 0xFB}}, // 12.5, 12.75
                {CounterType::TWO_OCTETS_FLOAT, BYTE_2, {0x83, 0x1E}, {0x83, 0x37}}, // -12.5, -12.25
                {CounterType::FOUR_OCTETS_FLOAT, BYTE_4, {0x41, 0x48, 0x00, 0x00}, {0x41, 0x4C, 0x00, 0x00}},
                {CounterType::FOUR_OCTETS_FLOAT, BYTE_4, {0xC1, 0x48, 0x00, 0x00}, {0xC1, 0x44, 0x00, 0x00}},
        };
    }

    /// 4 impulses per unit for the types that carry a fraction, else 1
    uint32_t pulsesFor(const uint8_t code)
    {
        constexpr uint32_t FOR_FRACTION = 4;
        if ((code == CounterType::TWO_OCTETS_FLOAT) || (code == CounterType::FOUR_OCTETS_FLOAT))
        {
            return FOR_FRACTION;
        }
        return 1;
    }

    struct RejectCase
    {
        uint8_t code;
        uint8_t objectType;
        Octets valid;   //!< a value that is set first: 7
        Octets invalid; //!< what is not a number, or too big
    };

    std::vector<RejectCase> rejectCases()
    {
        return {
                {CounterType::FOUR_OCTETS_FLOAT, BYTE_4, {0x40, 0xE0, 0x00, 0x00}, {0x7F, 0xC0, 0x00, 0x00}}, // NaN
                {CounterType::FOUR_OCTETS_FLOAT,
                 BYTE_4,
                 {0x40, 0xE0, 0x00, 0x00},
                 {0x7F, 0x80, 0x00, 0x00}}, // infinite
                {CounterType::FOUR_OCTETS_FLOAT,
                 BYTE_4,
                 {0x40, 0xE0, 0x00, 0x00},
                 {0xFF, 0x80, 0x00, 0x00}}, // -infinite
                {CounterType::FOUR_OCTETS_FLOAT, BYTE_4, {0x40, 0xE0, 0x00, 0x00}, {0x7F, 0x7F, 0xFF, 0xFF}}, // 3.4e38
                {CounterType::TWO_OCTETS_FLOAT, BYTE_2, {0x02, 0xBC}, {0x7F, 0xFF}},                          // invalid
        };
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "The meter reading goes on the bus as the type of the setting says", "[counter]")
{
    constexpr uint16_t EVERY = 3;
    constexpr uint32_t PULSES_PER_UNIT = 2;
    const TypeCase typeCase = GENERATE(from_range(typeCases()));
    In2Device device;
    startMeter(device, meterSetup(typeCase.code, PULSES_PER_UNIT, EVERY), typeCase.objectType);

    sendImpulses(device, CHANNEL, EVERY);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{typeCase.reading});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Wh and kWh: the multiplier scales the reading", "[counter]")
{
    constexpr uint16_t IMPULSES = 15;
    constexpr uint32_t PULSES_PER_KWH = 10; // 15 impulses are 1.5 kWh; few impulses keep the simulated time short
    const uint16_t multiplier = GENERATE(1, 1000);
    CounterSetup setup = meterSetup(CounterType::FOUR_OCTETS_SIGNED, PULSES_PER_KWH, IMPULSES);
    setup.multiplier = multiplier;
    In2Device device;
    startMeter(device, setup, BYTE_4);

    sendImpulses(device, CHANNEL, IMPULSES);
    Telegrams expected = {{0x00, 0x00, 0x00, 0x01}}; // 1.5 kWh, cut off
    if (multiplier == 1000)
    {
        expected = {{0x00, 0x00, 0x05, 0xDC}}; // 1500 Wh
    }
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == expected);
}

TEST_CASE_METHOD(In2TestFixture, "Litres and cubic metres of a water meter", "[counter]")
{
    constexpr uint16_t IMPULSES = 5;
    constexpr uint32_t PULSES_PER_CUBIC_METRE = 10; // 5 impulses are 0.5 cubic metres
    struct VolumeCase
    {
        uint8_t code;
        uint16_t multiplier;
        Octets reading;
    };
    const VolumeCase volumeCase =
            GENERATE(VolumeCase{CounterType::FOUR_OCTETS_UNSIGNED, 1000, {0x00, 0x00, 0x01, 0xF4}},
                     VolumeCase{CounterType::FOUR_OCTETS_UNSIGNED, 1, {0x00, 0x00, 0x00, 0x00}},
                     VolumeCase{CounterType::FOUR_OCTETS_FLOAT, 1, {0x3F, 0x00, 0x00, 0x00}});
    CounterSetup setup = meterSetup(volumeCase.code, PULSES_PER_CUBIC_METRE, IMPULSES);
    setup.multiplier = volumeCase.multiplier;
    In2Device device;
    startMeter(device, setup, BYTE_4);

    sendImpulses(device, CHANNEL, IMPULSES);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{volumeCase.reading});
}

TEST_CASE_METHOD(In2TestFixture, "Impulses that do not divide by the impulses per unit keep their fraction",
                 "[counter]")
{
    constexpr uint16_t IMPULSES = 100;
    constexpr uint32_t PULSES_PER_UNIT = 3;
    const FractionCase fractionCase = GENERATE(from_range(fractionCases()));
    In2Device device;
    startMeter(device, meterSetup(fractionCase.code, PULSES_PER_UNIT, IMPULSES), fractionCase.objectType);

    sendImpulses(device, CHANNEL, IMPULSES);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{fractionCase.reading});
}

TEST_CASE_METHOD(In2TestFixture, "A small DPT 14 reading is rounded to the nearest float", "[counter]")
{
    constexpr uint32_t PULSES_PER_CUBIC_METRE = 1000;
    In2Device device;
    startMeter(device, meterSetup(CounterType::FOUR_OCTETS_FLOAT, PULSES_PER_CUBIC_METRE, 1), BYTE_4);

    sendImpulses(device, CHANNEL, 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{{0x3A, 0x83, 0x12, 0x6F}}); // 0.001
}

TEST_CASE_METHOD(In2TestFixture, "DPT 9 rounds the exact value to hundredths below 20.48", "[counter]")
{
    constexpr uint32_t PULSES_PER_UNIT = 3;
    constexpr unsigned IMPULSES = 2; // 2/3 is 0.67, not 0.66
    In2Device device;
    startMeter(device, meterSetup(CounterType::TWO_OCTETS_FLOAT, PULSES_PER_UNIT, NEVER), BYTE_2);

    sendImpulses(device, CHANNEL, IMPULSES);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == Octets{0x00, 0x43});
}

TEST_CASE_METHOD(In2TestFixture, "A DPT 9 value with three impulses per unit is read back as it was set", "[counter]")
{
    constexpr uint32_t PULSES_PER_UNIT = 3;
    struct ThirdsCase
    {
        Octets value;
        Octets next; //!< after one more impulse
    };
    // 0.67 is 2 impulses, one more is 1.00; -0.67 is -2 impulses, one more is -1 impulse, -0.33
    const ThirdsCase thirdsCase =
            GENERATE(ThirdsCase{{0x00, 0x43}, {0x00, 0x64}}, ThirdsCase{{0x87, 0xBD}, {0x87, 0xDF}});
    In2Device device;
    startMeter(device, meterSetup(CounterType::TWO_OCTETS_FLOAT, PULSES_PER_UNIT, NEVER), BYTE_2);

    writeCounterData(device, CHANNEL, OBJECT_COUNTER, thirdsCase.value);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == thirdsCase.value);
    sendImpulses(device, CHANNEL, 1);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == thirdsCase.next);
}

TEST_CASE_METHOD(In2TestFixture, "DPT 9 changes its exponent at 20.48", "[counter]")
{
    constexpr uint32_t PULSES_PER_UNIT = 100;
    struct StepCase
    {
        uint16_t multiplier; //!< one impulse is this many hundredths
        Octets reading;
    };
    // 20.47 is the last value with the exponent 0; 20.49 is 2049 hundredths, rounded half up to 1025 * 2
    const StepCase stepCase =
            GENERATE(StepCase{2047, {0x07, 0xFF}}, StepCase{2048, {0x0C, 0x00}}, StepCase{2049, {0x0C, 0x01}});
    CounterSetup setup = meterSetup(CounterType::TWO_OCTETS_FLOAT, PULSES_PER_UNIT, 1);
    setup.multiplier = stepCase.multiplier;
    In2Device device;
    startMeter(device, setup, BYTE_2);

    sendImpulses(device, CHANNEL, 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{stepCase.reading});
}

TEST_CASE_METHOD(In2TestFixture, "DPT 9 holds its greatest and least value when set", "[counter]")
{
    const Octets limit = GENERATE(Octets{0x7F, 0xFE}, Octets{0xF8, 0x00}); // 670433.28 and -671088.64
    In2Device device;
    startMeter(device, meterSetup(CounterType::TWO_OCTETS_FLOAT, 1, NEVER), BYTE_2);

    writeCounterData(device, CHANNEL, OBJECT_COUNTER, limit);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == limit);
}

TEST_CASE_METHOD(In2TestFixture, "The meter reading can be read between two telegrams", "[counter]")
{
    constexpr uint16_t EVERY = 10;
    In2Device device;
    startMeter(device, meterSetup(CounterType::FOUR_OCTETS_UNSIGNED, 1, EVERY), BYTE_4);

    sendImpulses(device, CHANNEL, EVERY - 1);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == Octets{0x00, 0x00, 0x00, 0x09});
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).empty());
    sendImpulses(device, CHANNEL, 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{{0x00, 0x00, 0x00, 0x0A}});
}

TEST_CASE_METHOD(In2TestFixture, "The greatest value of a type stays while counting goes on, a reset starts again",
                 "[counter]")
{
    constexpr unsigned MORE = 2;
    const LimitCase limitCase = GENERATE(from_range(limitCases()));
    CounterSetup setup = meterSetup(limitCase.code, 1, static_cast<uint16_t>(limitCase.impulses));
    setup.multiplier = limitCase.multiplier;
    In2Device device;
    startMeter(device, setup, limitCase.objectType);

    sendImpulses(device, CHANNEL, limitCase.impulses);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{limitCase.greatest});
    sendImpulses(device, CHANNEL, MORE);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == limitCase.greatest);

    writeCounterObject(device, CHANNEL, OBJECT_RESET, RESET);
    sendImpulses(device, CHANNEL, 1);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == limitCase.oneImpulse);
}

TEST_CASE_METHOD(In2TestFixture, "A value written to the meter reading is read back and counting goes on from it",
                 "[counter]")
{
    const SetCase setCase = GENERATE(from_range(setCases()));
    In2Device device;
    startMeter(device, meterSetup(setCase.code, pulsesFor(setCase.code), NEVER), setCase.objectType);

    writeCounterData(device, CHANNEL, OBJECT_COUNTER, setCase.value);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == setCase.value);
    sendImpulses(device, CHANNEL, 1);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == setCase.next);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).empty());
}

TEST_CASE_METHOD(In2TestFixture, "A value that is not a number or too big is dropped", "[counter]")
{
    const RejectCase rejectCase = GENERATE(from_range(rejectCases()));
    In2Device device;
    startMeter(device, meterSetup(rejectCase.code, 1, NEVER), rejectCase.objectType);
    writeCounterData(device, CHANNEL, OBJECT_COUNTER, rejectCase.valid);

    writeCounterData(device, CHANNEL, OBJECT_COUNTER, rejectCase.invalid);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == rejectCase.valid);
}

TEST_CASE_METHOD(In2TestFixture, "A value the internal count cannot hold is dropped", "[counter]")
{
    constexpr uint32_t PULSES_PER_UNIT = 100000;
    constexpr uint16_t DIVISOR = 50000;
    CounterSetup setup = meterSetup(CounterType::FOUR_OCTETS_UNSIGNED, PULSES_PER_UNIT, NEVER);
    setup.divisor = DIVISOR;
    In2Device device;
    startMeter(device, setup, BYTE_4);
    writeCounterData(device, CHANNEL, OBJECT_COUNTER, {0x00, 0x00, 0x00, 0x01});

    // 4,000,000,000 units would be 2 * 10^19 impulses with a multiplier of 1
    writeCounterData(device, CHANNEL, OBJECT_COUNTER, {0xEE, 0x6B, 0x28, 0x00});
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == Octets{0x00, 0x00, 0x00, 0x01});
}

TEST_CASE_METHOD(In2TestFixture, "A big value with many impulses per unit is calculated without overflow", "[counter]")
{
    constexpr uint32_t PULSES_PER_UNIT = 100000;
    constexpr uint16_t DIVISOR = 50000;
    const Octets value = {0xEE, 0x6B, 0x28, 0x00}; // 4,000,000,000: 4 * 10^14 impulses, times 50000 is over 2^64
    CounterSetup setup = meterSetup(CounterType::FOUR_OCTETS_UNSIGNED, PULSES_PER_UNIT, NEVER);
    setup.multiplier = DIVISOR;
    setup.divisor = DIVISOR;
    In2Device device;
    startMeter(device, setup, BYTE_4);

    writeCounterData(device, CHANNEL, OBJECT_COUNTER, value);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == value);
    sendImpulses(device, CHANNEL, 1);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == value);
}

TEST_CASE_METHOD(In2TestFixture, "The greatest 4 octet value stays when one more impulse comes", "[counter]")
{
    In2Device device;
    startMeter(device, meterSetup(CounterType::FOUR_OCTETS_UNSIGNED, 1, NEVER), BYTE_4);

    writeCounterData(device, CHANNEL, OBJECT_COUNTER, {0xFF, 0xFF, 0xFF, 0xFF});
    sendImpulses(device, CHANNEL, 1);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == Octets{0xFF, 0xFF, 0xFF, 0xFF});
}

TEST_CASE_METHOD(In2TestFixture, "Setting and resetting the meter reading send nothing and start counting to N again",
                 "[counter]")
{
    constexpr uint16_t EVERY = 3;
    In2Device device;
    startMeter(device, meterSetup(CounterType::FOUR_OCTETS_UNSIGNED, 1, EVERY), BYTE_4);

    sendImpulses(device, CHANNEL, EVERY - 1);
    writeCounterData(device, CHANNEL, OBJECT_COUNTER, {0x00, 0x00, 0x00, 0x64});
    sendImpulses(device, CHANNEL, EVERY - 1);
    CHECK(device.sentCount() == 0);
    sendImpulses(device, CHANNEL, 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{{0x00, 0x00, 0x00, 0x67}});

    writeCounterObject(device, CHANNEL, OBJECT_RESET, RESET);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == Octets{0x00, 0x00, 0x00, 0x00});
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).empty());
}
