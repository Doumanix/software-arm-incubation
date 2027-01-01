/*
 *  dim_steps_function.cpp - The function "Dimming", subfunction "dimming with steps", of one input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "dim_steps_function.h"

#include "channel_pair.h"
#include "level_step.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t STEP_OFFSET = 4;
    constexpr uint32_t LOWER_LIMIT_OFFSET = 12;
    constexpr uint32_t UPPER_LIMIT_OFFSET = 16;
    constexpr uint32_t REPEAT_TIME_OFFSET = 30; //!< 16 bit, time for the long keypress and between two steps
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;

    constexpr uint8_t MAIN_TYPE_STEPS = 5;
    constexpr uint8_t SUB_TYPE_STEPS = 1;
    constexpr uint8_t SUB_TYPE_SHIFT_SECOND = 0; //!< the setting of the second input of a pair of "Shift value"
    constexpr uint8_t OBJECT_TYPE_ONE_OCTET = 2;

    // Objects of the channel
    constexpr uint8_t OBJECT_STATUS = 3;
    constexpr uint8_t OBJECT_VALUE = 4;
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void DimStepsFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                                 const uint8_t channel)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    pressed = false;
    longPress = false;
    lastBrighter = true;
    lock.reset();
    key.configure(parameters, channel, REPEAT_TIME_OFFSET);
    active = isDimmingSteps(parameters, channel) && configureLimits(parameters, channel);
    level = lowerLimit;
}

bool DimStepsFunction::isDimmingSteps(const ApplicationParameters& parameters, const uint8_t channel)
{
    if ((parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_STEPS) ||
        (parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET) != SUB_TYPE_STEPS))
    {
        return false;
    }

    // The first input of a pair of "Shift value" has the same setting
    const PairRole role =
            ChannelPair::roleOf(parameters, channel, MAIN_TYPE_STEPS, SUB_TYPE_STEPS, SUB_TYPE_SHIFT_SECOND);
    return role != PairRole::First;
}

bool DimStepsFunction::configureLimits(const ApplicationParameters& parameters, const uint8_t channel)
{
    step = parameters.channelOctet(channel, STEP_OFFSET);
    lowerLimit = parameters.channelOctet(channel, LOWER_LIMIT_OFFSET);
    upperLimit = parameters.channelOctet(channel, UPPER_LIMIT_OFFSET);
    const bool oneOctet = (parameters.channelOctet(channel, OBJECT_TYPE_OFFSET) == OBJECT_TYPE_ONE_OCTET);
    return oneOctet && (step != 0) && (lowerLimit < upperLimit);
}

void DimStepsFunction::start(const bool readStatus)
{
    if (readStatus && active)
    {
        comObjects->requestObjectRead(firstObject + OBJECT_STATUS);
    }
}

void DimStepsFunction::edge(const Edge input)
{
    if (!active)
    {
        return;
    }
    if (input == Edge::Closing)
    {
        press();
    }
    else if (input == Edge::Opening)
    {
        release();
    }
}

void DimStepsFunction::press()
{
    key.release();
    longPress = false;
    pressed = !lock.locked(); // a locked key acts after it is pressed again
    if (pressed)
    {
        key.press();
    }
}

void DimStepsFunction::release()
{
    stepWhenLong(); // the time ends in the same loop pass as the key is released: the keypress is long
    const bool toggles = pressed && !longPress;
    pressed = false;
    key.release();
    if (!toggles)
    {
        return;
    }

    uint8_t newLevel = upperLimit;
    if (level > lowerLimit)
    {
        newLevel = lowerLimit;
    }
    send(newLevel);
}

void DimStepsFunction::poll()
{
    if (!active)
    {
        return;
    }
    if (lock.locked())
    {
        pressed = false;
        key.release();
        return;
    }
    stepWhenLong();
}

void DimStepsFunction::stepWhenLong()
{
    if (!pressed || !key.expired())
    {
        return;
    }

    // The direction is taken when the first step is sent and kept while the key is held
    if (!longPress)
    {
        longPress = true;
        lastBrighter = brighter();
    }
    key.press(); // the next step comes after the time again, unless the limit ends the repetition
    uint8_t limit = lowerLimit;
    if (lastBrighter)
    {
        limit = upperLimit;
    }
    const uint8_t next = steppedLevel(level, step, lastBrighter, lowerLimit, upperLimit);
    send(next);
    if (next == limit)
    {
        key.release(); // the repetition ends when the limit is sent
    }
}

bool DimStepsFunction::brighter() const
{
    if (level <= lowerLimit)
    {
        return true;
    }
    if (level >= upperLimit)
    {
        return false;
    }
    return !lastBrighter;
}

void DimStepsFunction::send(const uint8_t newLevel)
{
    level = newLevel;
    if (comObjects->objectType(firstObject + OBJECT_VALUE) == BYTE_1)
    {
        comObjects->objectWrite(firstObject + OBJECT_VALUE, level);
    }
}

void DimStepsFunction::setLocked(const bool newLocked)
{
    if (lock.set(newLocked) && lock.locked())
    {
        pressed = false;
        key.release();
    }
}

void DimStepsFunction::objectUpdated(const uint8_t channelObject)
{
    if (!active)
    {
        return;
    }
    if (channelObject == OBJECT_LOCK)
    {
        setLocked(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0);
        return;
    }
    const bool oneOctet = (comObjects->objectType(firstObject + OBJECT_STATUS) == BYTE_1);
    if ((channelObject == OBJECT_STATUS) && oneOctet && !pressed)
    {
        level = static_cast<uint8_t>(comObjects->objectRead(firstObject + OBJECT_STATUS));
    }
}
