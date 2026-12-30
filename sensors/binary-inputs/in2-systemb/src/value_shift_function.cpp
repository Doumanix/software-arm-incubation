/*
 *  value_shift_function.cpp - The function "Values", subfunction "Shift value", of two inputs as a pair.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "value_shift_function.h"

#include "channel_pair.h"

namespace
{
    // Octets of the parameters of the first channel of a pair
    constexpr uint32_t STEP_OFFSET = 4;
    constexpr uint32_t LOWER_LIMIT_OFFSET = 12;
    constexpr uint32_t UPPER_LIMIT_OFFSET = 16;
    constexpr uint32_t REPEAT_TIME_OFFSET = 30; //!< 16 bit, time between two steps
    constexpr uint32_t TIMER_OPTIONS_OFFSET = 32;
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;

    constexpr uint8_t MAIN_TYPE_SHIFT = 5;
    constexpr uint8_t SUB_TYPE_UP = 1;
    constexpr uint8_t SUB_TYPE_DOWN = 0;
    constexpr uint8_t OBJECT_TYPE_ONE_OCTET = 2;

    // The bits of the octet at TIMER_OPTIONS_OFFSET that switch the repetition on
    constexpr uint8_t TIMER_ON_ACTIVE_Pos = 6;
    constexpr uint8_t TIMER_OFF_ACTIVE_Pos = 7;

    // Objects of the channel
    constexpr uint8_t OBJECT_VALUE = 0;
    constexpr uint8_t OBJECT_STATUS = 3;
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void ValueShiftFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                                   const uint8_t channel, ValueShiftFunction& neighbour)
{
    comObjects = &comObjectsInstance;
    firstObject = pairFirst(channel) * OBJECTS_PER_CHANNEL;
    repeats = false;
    level = 0;
    lock.reset();
    holder = this;
    kind = kindOf(parameters, channel);
    if (kind == Kind::None)
    {
        return;
    }

    // The inputs of a pair use the parameters, the objects and the lock of the first channel
    const uint8_t parameterChannel = pairFirst(channel);
    if (kind == Kind::Down)
    {
        holder = &neighbour;
    }
    if (!trigger.configure(parameters, parameterChannel) || !configureLimits(parameters, parameterChannel))
    {
        kind = Kind::None;
        return;
    }

    const uint8_t options = parameters.channelOctet(parameterChannel, TIMER_OPTIONS_OFFSET);
    repeats = ApplicationParameters::bitSet(options, TIMER_ON_ACTIVE_Pos) &&
              ApplicationParameters::bitSet(options, TIMER_OFF_ACTIVE_Pos);
    key.configure(parameters, parameterChannel, REPEAT_TIME_OFFSET);
    level = lowerLimit;
}

ValueShiftFunction::Kind ValueShiftFunction::kindOf(const ApplicationParameters& parameters, const uint8_t channel)
{
    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_SHIFT)
    {
        return Kind::None;
    }

    // A pair needs the first input in an even channel and the second input in the next one
    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    const uint16_t partnerSubType = ChannelPair::partnerSetting(parameters, channel, MAIN_TYPE_SHIFT);
    const bool firstChannel = ChannelPair::isFirst(channel);
    if ((subType == SUB_TYPE_UP) && firstChannel && (partnerSubType == SUB_TYPE_DOWN))
    {
        return Kind::Up;
    }
    if ((subType == SUB_TYPE_DOWN) && !firstChannel && (partnerSubType == SUB_TYPE_UP))
    {
        return Kind::Down;
    }
    return Kind::None;
}

bool ValueShiftFunction::configureLimits(const ApplicationParameters& parameters, const uint8_t channel)
{
    step = parameters.channelOctet(channel, STEP_OFFSET);
    lowerLimit = parameters.channelOctet(channel, LOWER_LIMIT_OFFSET);
    upperLimit = parameters.channelOctet(channel, UPPER_LIMIT_OFFSET);
    const bool oneOctet = (parameters.channelOctet(channel, OBJECT_TYPE_OFFSET) == OBJECT_TYPE_ONE_OCTET);
    return oneOctet && (step != 0) && (lowerLimit <= upperLimit);
}

void ValueShiftFunction::start(const bool readStatus)
{
    if (readStatus && (kind == Kind::Up))
    {
        comObjects->requestObjectRead(firstObject + OBJECT_STATUS);
    }
}

void ValueShiftFunction::edge(const Edge input)
{
    if (kind == Kind::None)
    {
        return;
    }
    if (trigger.pressing(input))
    {
        press();
    }
    if (trigger.releasing(input))
    {
        key.release();
    }
}

void ValueShiftFunction::press()
{
    key.release();
    if (holder->lock.locked())
    {
        return; // a locked key acts after it is pressed again
    }
    if (repeats)
    {
        key.press();
    }
    shift();
}

void ValueShiftFunction::poll()
{
    if (kind == Kind::None)
    {
        return;
    }
    if (holder->lock.locked())
    {
        key.release();
        return;
    }
    if (key.expired())
    {
        key.press(); // the next step comes after the time again, unless the limit ends the repetition
        shift();
    }
}

void ValueShiftFunction::shift()
{
    // The value is calculated wider than the octet: it never wraps around. A value outside of the limits (from the
    // status object) comes back between them with the next step.
    int next = holder->level;
    int limit = lowerLimit;
    if (kind == Kind::Up)
    {
        next += step;
        limit = upperLimit;
    }
    else
    {
        next -= step;
    }
    if (next > upperLimit)
    {
        next = upperLimit;
    }
    if (next < lowerLimit)
    {
        next = lowerLimit;
    }

    holder->level = static_cast<uint8_t>(next);
    if (comObjects->objectType(firstObject + OBJECT_VALUE) == BYTE_1)
    {
        comObjects->objectWrite(firstObject + OBJECT_VALUE, holder->level);
    }
    if (next == limit)
    {
        key.release(); // the repetition ends when the limit is sent
    }
}

void ValueShiftFunction::setLocked(const bool newLocked)
{
    if (lock.set(newLocked) && lock.locked())
    {
        key.release();
    }
}

void ValueShiftFunction::objectUpdated(const uint8_t channelObject)
{
    if ((kind == Kind::None) || (holder != this))
    {
        return;
    }
    if (channelObject == OBJECT_LOCK)
    {
        setLocked(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0);
        return;
    }
    if ((channelObject == OBJECT_STATUS) && (comObjects->objectType(firstObject + OBJECT_STATUS) == BYTE_1))
    {
        level = static_cast<uint8_t>(comObjects->objectRead(firstObject + OBJECT_STATUS));
    }
}
