/*
 *  counter_function.cpp - The function "Counting" of an input: impulses and the one bit counter.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_function.h"

#include <limits>

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t PULSES_OFFSET = 4;      //!< 32 bit, impulses per unit
    constexpr uint32_t MULTIPLIER_OFFSET = 8;  //!< 16 bit, multiplier of the counter
    constexpr uint32_t THRESHOLD_OFFSET = 10;  //!< 16 bit, the threshold of the one bit counter
    constexpr uint32_t SEND_EVERY_OFFSET = 28; //!< 16 bit, N
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;
    constexpr uint32_t COUNT_ON_OFFSET = 38;
    constexpr uint32_t DEBOUNCE_OFFSET = 39; //!< 8 bit, milliseconds

    constexpr uint8_t MAIN_TYPE_COUNTER = 4;
    constexpr uint8_t SUB_TYPE_COUNTER = 0;
    constexpr uint8_t OBJECT_TYPE_BIT = 0;

    constexpr uint8_t COUNT_ON_OPENING = 0;
    constexpr uint8_t COUNT_ON_CLOSING = 1;
    constexpr uint8_t COUNT_ON_BOTH = 2;

    /// With this threshold the one bit counter sends ON every N impulses ("pulse telegram")
    constexpr uint32_t PULSE_TELEGRAM_THRESHOLD = 1;

    constexpr unsigned int OCTET_BITS = 8;
    constexpr unsigned int WORD_BITS = 16;
    constexpr uint32_t WORD_OCTETS = 2;

    constexpr int64_t IMPULSES_MAX = std::numeric_limits<int64_t>::max();

    // Objects of the channel
    constexpr uint8_t OBJECT_COUNTER = 0;
    constexpr uint8_t OBJECT_RESET = 2;
    constexpr uint8_t OBJECT_LOCK = 5;

    /// The 32 bit parameter at @p offset, the most significant octet first
    uint32_t channelLong(const ApplicationParameters& parameters, const uint8_t channel, const uint32_t offset)
    {
        const uint32_t high = parameters.channelWord(channel, offset);
        return (high << WORD_BITS) | parameters.channelWord(channel, offset + WORD_OCTETS);
    }

    /// Puts @p raw into the value of @p object without sending it: the octets go in the order of the object
    void storeValue(ComObjects& comObjects, const int object, uint32_t raw)
    {
        uint8_t* value = comObjects.objectValuePtr(object);
        if (value == nullptr)
        {
            return;
        }
        const int size = comObjects.objectSize(object);
        for (int index = 0; index < size; index++)
        {
            value[index] = static_cast<uint8_t>(raw);
            raw >>= OCTET_BITS;
        }
    }
} // namespace

void CounterFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                                const uint8_t channel)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    ownDebounce = false;
    active = false;
    started = false;
    sinceSend = 0;
    impulses = 0;
    lock.reset();

    if ((parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_COUNTER) ||
        (parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET) != SUB_TYPE_COUNTER))
    {
        return;
    }
    ownDebounce = true;
    debounceMs = parameters.channelOctet(channel, DEBOUNCE_OFFSET);

    const uint8_t countOn = parameters.channelOctet(channel, COUNT_ON_OFFSET);
    countClosing = (countOn == COUNT_ON_CLOSING) || (countOn == COUNT_ON_BOTH);
    countOpening = (countOn == COUNT_ON_OPENING) || (countOn == COUNT_ON_BOTH);
    const bool knownCountOn = countClosing || countOpening;

    sendEvery = parameters.channelWord(channel, SEND_EVERY_OFFSET);
    threshold = parameters.channelWord(channel, THRESHOLD_OFFSET);
    const bool complete = (sendEvery != 0) && (channelLong(parameters, channel, PULSES_OFFSET) != 0) &&
                          (parameters.channelWord(channel, MULTIPLIER_OFFSET) != 0);
    const bool knownType = parameters.channelOctet(channel, OBJECT_TYPE_OFFSET) == OBJECT_TYPE_BIT;
    active = knownCountOn && knownType && complete;
    if (active)
    {
        storeState();
    }
}

uint32_t CounterFunction::debounceTime(const uint32_t generalMs) const
{
    if (ownDebounce)
    {
        return debounceMs;
    }
    return generalMs;
}

void CounterFunction::start()
{
    started = true;
}

void CounterFunction::edge(const Edge input)
{
    const bool counts = ((input == Edge::Closing) && countClosing) || ((input == Edge::Opening) && countOpening);
    if (active && counts)
    {
        count();
    }
}

void CounterFunction::objectUpdated(const uint8_t channelObject)
{
    if (!active)
    {
        return;
    }
    if (channelObject == OBJECT_LOCK)
    {
        const bool locked = comObjects->objectRead(firstObject + OBJECT_LOCK) != 0;
        static_cast<void>(lock.set(locked)); // nothing is done when the state changes
        return;
    }
    const bool resets = (channelObject == OBJECT_RESET) && (comObjects->objectRead(firstObject + OBJECT_RESET) != 0);
    if (resets)
    {
        reset();
    }
}

void CounterFunction::count()
{
    if (impulses < IMPULSES_MAX)
    {
        impulses++;
    }
    storeState();
    sinceSend++;
    if (sinceSend < sendEvery)
    {
        return;
    }
    sinceSend = 0;
    send();
}

void CounterFunction::reset()
{
    impulses = 0;
    sinceSend = 0;
    storeState();
}

bool CounterFunction::bitState() const
{
    if (threshold == PULSE_TELEGRAM_THRESHOLD)
    {
        return true;
    }
    return impulses > static_cast<int64_t>(threshold);
}

bool CounterFunction::canSend() const
{
    return started && !lock.locked();
}

void CounterFunction::storeState()
{
    const int object = firstObject + OBJECT_COUNTER;
    if (comObjects->objectType(object) != BIT_1)
    {
        return; // the group object does not fit the setting: nothing goes into it and nothing is sent
    }
    storeValue(*comObjects, object, bitState());
}

void CounterFunction::send()
{
    const int object = firstObject + OBJECT_COUNTER;
    if (canSend() && (comObjects->objectType(object) == BIT_1))
    {
        comObjects->objectWritten(object);
    }
}
