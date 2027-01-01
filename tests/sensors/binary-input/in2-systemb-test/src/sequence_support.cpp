/*
 *  sequence_support.cpp - Helpers of the tests of the function "Sequence": objects, steps and the telegrams.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "sequence_support.h"

#include <algorithm>

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr uint8_t FLOAT_HIGH = 0x0C;
    constexpr uint8_t FLOAT_LOW = 0x1A;
    constexpr uint8_t SOME_OCTET_VALUE = 0xA5;
    constexpr uint8_t RGB_RED = 0x12;
    constexpr uint8_t RGB_GREEN = 0x34;
    constexpr uint8_t RGB_BLUE = 0x56;
} // namespace

std::ostream& operator<<(std::ostream& stream, const SequenceTelegram& telegram)
{
    stream << telegram.atMs << " ms, object " << telegram.object << ", data";
    for (const uint8_t octet: telegram.data)
    {
        stream << ' ' << static_cast<unsigned>(octet);
    }
    return stream;
}

uint8_t sequenceObjectType(const uint8_t valueType)
{
    switch (valueType)
    {
        case ValueType::TWO_BITS:
            return BIT_2;
        case ValueType::ONE_OCTET:
            return BYTE_1;
        case ValueType::TWO_OCTETS_FLOAT:
        case ValueType::TWO_OCTETS_UNSIGNED:
            return BYTE_2;
        case ValueType::THREE_OCTETS:
            return BYTE_3;
        default:
            return BIT_1;
    }
}

SequenceStep activeStep(const ValueSetup& value, const uint16_t delaySeconds)
{
    return {true, value, delaySeconds};
}

SequenceStep inactiveStep(const uint16_t delaySeconds)
{
    return {false, {}, delaySeconds};
}

SequenceSetup sampleSequence(const uint16_t firstDelay, const uint16_t secondDelay, const uint16_t thirdDelay,
                             const uint16_t fourthDelay)
{
    return {activeStep({ValueType::TWO_OCTETS_FLOAT, {FLOAT_HIGH, FLOAT_LOW}}, firstDelay),
            activeStep({ValueType::ONE_OCTET, {SOME_OCTET_VALUE}}, secondDelay),
            activeStep({ValueType::THREE_OCTETS, {RGB_RED, RGB_GREEN, RGB_BLUE}}, thirdDelay),
            activeStep({ValueType::TWO_BITS, {2}}, fourthDelay)};
}

void addSequenceObjects(std::vector<GroupObjectSetup>& objects, const uint8_t channel, const SequenceSetup& setup)
{
    for (uint8_t step = 0; step < SEQUENCE_STEPS; step++)
    {
        uint8_t objectType = BIT_1;
        if (setup[step].active)
        {
            objectType = sequenceObjectType(setup[step].value.type);
        }
        objects.push_back(groupObject(channelObject(channel, step), FLAGS_COMM_TRANS, objectType));
    }
    objects.push_back(groupObject(channelObject(channel, OBJECT_SEQUENCE_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
}

SequenceRecorder::SequenceRecorder(In2Device& observedDevice) :
    device(observedDevice),
    seen(observedDevice.sentTelegrams().size())
{}

void SequenceRecorder::run(const unsigned milliseconds, const unsigned stepMs)
{
    unsigned passed = 0;
    while (passed < milliseconds)
    {
        const unsigned step = std::min(stepMs, milliseconds - passed);
        device.advance(step, step);
        passed += step;
        elapsedMs += step;
        const std::vector<SentTelegram>& sent = device.sentTelegrams();
        for (; seen < sent.size(); seen++)
        {
            const uint16_t object = static_cast<uint16_t>(sent[seen].destination - objectAddress(0));
            noted.push_back({elapsedMs, object, sent[seen].data});
        }
    }
}
