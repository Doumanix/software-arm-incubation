/*
 *  counter_function.cpp - The function "Counting" of an input: impulses, meter reading and the 1 bit counter.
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
    constexpr uint32_t MULTIPLIER_OFFSET = 8;  //!< 16 bit, multiplier of the meter reading
    constexpr uint32_t DIVISOR_OFFSET = 10;    //!< 16 bit, divisor of the meter reading, the threshold of 1 bit
    constexpr uint32_t SEND_EVERY_OFFSET = 28; //!< 16 bit, N
    constexpr uint32_t CYCLE_TIME_OFFSET = 30; //!< 16 bit, seconds
    constexpr uint32_t OPTIONS_OFFSET = 32;    //!< bit field: cyclic sending
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;
    constexpr uint32_t COUNT_ON_OFFSET = 38;
    constexpr uint32_t DEBOUNCE_OFFSET = 39; //!< 8 bit, milliseconds

    /// Cyclic sending is on if both of these bits of the octet at OPTIONS_OFFSET are set
    constexpr uint8_t CYCLIC_TIMER_Pos = 6;
    constexpr uint8_t CYCLIC_Pos = 7;

    constexpr uint8_t MAIN_TYPE_COUNTER = 4;
    constexpr uint8_t SUB_TYPE_COUNTER = 0;

    constexpr uint8_t COUNT_ON_OPENING = 0;
    constexpr uint8_t COUNT_ON_CLOSING = 1;
    constexpr uint8_t COUNT_ON_BOTH = 2;

    /// With this threshold the one bit counter sends ON every N impulses ("pulse telegram")
    constexpr uint32_t PULSE_TELEGRAM_THRESHOLD = 1;

    constexpr unsigned int WORD_BITS = 16;
    constexpr uint32_t WORD_OCTETS = 2;

    constexpr int64_t IMPULSES_MAX = std::numeric_limits<int64_t>::max();

    // Objects of the channel
    constexpr uint8_t OBJECT_COUNTER = 0;
    constexpr uint8_t OBJECT_MOMENTARY = 1;
    constexpr uint8_t OBJECT_RESET = 2;
    constexpr uint8_t OBJECT_LOCK = 5;

    /// The 32 bit parameter at @p offset, the most significant octet first
    uint32_t channelLong(const ApplicationParameters& parameters, const uint8_t channel, const uint32_t offset)
    {
        const uint32_t high = parameters.channelWord(channel, offset);
        return (high << WORD_BITS) | parameters.channelWord(channel, offset + WORD_OCTETS);
    }
} // namespace

void CounterFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                                const uint8_t channel, CounterBackup& backupInstance)
{
    comObjects = &comObjectsInstance;
    backup = &backupInstance;
    channelIndex = channel;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    ownDebounce = false;
    active = false;
    started = false;
    cycle.stop();
    cycleMs = 0;
    rate.stop();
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

    const uint8_t typeCode = parameters.channelOctet(channel, OBJECT_TYPE_OFFSET);
    bitCounter = typeCode == CounterValue::CODE_BIT_1;
    const bool knownType = bitCounter || value.configure(typeCode);

    sendEvery = parameters.channelWord(channel, SEND_EVERY_OFFSET);
    pulses = channelLong(parameters, channel, PULSES_OFFSET);
    multiplier = parameters.channelWord(channel, MULTIPLIER_OFFSET);
    divisor = parameters.channelWord(channel, DIVISOR_OFFSET);
    const bool divisorSet = bitCounter || (divisor != 0); // with 1 bit it is the threshold, 0 is a threshold
    const bool complete = (sendEvery != 0) && (pulses != 0) && (multiplier != 0) && divisorSet;
    active = knownCountOn && knownType && complete;
    if (!active)
    {
        return;
    }

    const uint8_t options = parameters.channelOctet(channel, OPTIONS_OFFSET);
    if (ApplicationParameters::bitSet(options, CYCLIC_TIMER_Pos) && ApplicationParameters::bitSet(options, CYCLIC_Pos))
    {
        cycleMs = parameters.channelWord(channel, CYCLE_TIME_OFFSET) * MILLISECONDS_PER_SECOND;
    }
    if (!bitCounter)
    {
        rate.configure(*comObjects, parameters, channel, firstObject + OBJECT_MOMENTARY, pulses);
    }

    // The count stays over a download; the impulses are kept, so the reading follows new units, multiplier and type
    impulses = backup->impulses(channel);
    sinceSend = backup->sinceSend(channel);
    if (sinceSend >= sendEvery)
    {
        sinceSend = 0; // N is smaller now
    }
    remember(CounterBackup::Cause::Other);
    storeState();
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
    cycle.start(cycleMs);
    rate.start();
}

void CounterFunction::edge(const Edge input)
{
    const bool counts = ((input == Edge::Closing) && countClosing) || ((input == Edge::Opening) && countOpening);
    if (active && counts)
    {
        count();
    }
}

void CounterFunction::poll()
{
    if (!active)
    {
        return;
    }
    rate.poll(canSend());
    if (cycle.expired())
    {
        sendCyclic();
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
    const bool sets = (channelObject == OBJECT_COUNTER) && !bitCounter;
    if (sets)
    {
        setReading();
    }
    const bool resets = (channelObject == OBJECT_RESET) && (comObjects->objectRead(firstObject + OBJECT_RESET) != 0);
    if (resets)
    {
        reset();
    }
}

void CounterFunction::count()
{
    rate.impulse();
    if (impulses < IMPULSES_MAX)
    {
        impulses++;
    }
    sinceSend++;
    const bool reached = sinceSend >= sendEvery;
    if (reached)
    {
        sinceSend = 0;
    }
    remember(CounterBackup::Cause::Impulse);
    if (!reached)
    {
        storeState();
        return;
    }
    send();
}

void CounterFunction::reset()
{
    impulses = 0;
    sinceSend = 0;
    remember(CounterBackup::Cause::Other);
    storeState();
}

void CounterFunction::setReading()
{
    if (!objectFits())
    {
        return;
    }
    int64_t newImpulses = 0;
    if (value.impulses(comObjects->objectRead(firstObject + OBJECT_COUNTER), pulses, multiplier, divisor, newImpulses))
    {
        impulses = newImpulses;
        sinceSend = 0;
    }
    remember(CounterBackup::Cause::Other);
    storeState(); // the object reads as the count does: a dropped value is not kept
}

bool CounterFunction::bitState() const
{
    if (divisor == PULSE_TELEGRAM_THRESHOLD)
    {
        return true;
    }
    return impulses > static_cast<int64_t>(divisor);
}

uint32_t CounterFunction::stateRaw() const
{
    if (bitCounter)
    {
        return bitState();
    }
    const bool negative = impulses < 0;
    uint64_t magnitude = static_cast<uint64_t>(impulses);
    if (negative)
    {
        magnitude = static_cast<uint64_t>(-impulses);
    }
    return value.raw(negative, magnitude, multiplier, pulses, divisor);
}

bool CounterFunction::objectFits() const
{
    const int object = firstObject + OBJECT_COUNTER;
    if (bitCounter)
    {
        return comObjects->objectType(object) == BIT_1;
    }
    return value.fits(*comObjects, object);
}

bool CounterFunction::canSend() const
{
    return started && !lock.locked();
}

void CounterFunction::remember(const CounterBackup::Cause cause)
{
    backup->update(channelIndex, impulses, sinceSend, cause);
}

void CounterFunction::storeState()
{
    if (objectFits()) // else the group object does not fit the setting: nothing goes into it and nothing is sent
    {
        CounterValue::store(*comObjects, firstObject + OBJECT_COUNTER, stateRaw());
    }
}

void CounterFunction::send()
{
    storeState();
    if (canSend() && objectFits())
    {
        comObjects->objectWritten(firstObject + OBJECT_COUNTER);
    }
}

void CounterFunction::sendCyclic()
{
    cycle.start(cycleMs);
    if (bitCounter && (divisor == PULSE_TELEGRAM_THRESHOLD))
    {
        return; // the pulse telegram has no state to repeat
    }
    send();
    if (canSend())
    {
        rate.sendCurrent();
    }
}
