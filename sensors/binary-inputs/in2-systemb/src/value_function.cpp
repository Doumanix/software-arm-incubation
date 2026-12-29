/*
 *  value_function.cpp - The function "Values" of an input: send a value when the contact changes.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "value_function.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t VALUE_OFFSET = 4;             //!< the value of object 0
    constexpr uint32_t ADDITIONAL_VALUE_OFFSET = 16; //!< the value of the additional object
    constexpr uint32_t VALUE_TYPE_OFFSET = 20;       //!< the type of the value of object 0
    constexpr uint32_t ADDITIONAL_TYPE_OFFSET = 23;  //!< the type of the value of the additional object
    constexpr uint32_t TIME_OFFSET = 30;             //!< 16 bit time: the group control, 8000h: additional object
    constexpr uint32_t TRIGGER_OFFSET = 38;          //!< the contact change that sends

    constexpr uint8_t MAIN_TYPE_VALUES = 0;
    constexpr uint8_t SUB_TYPE_SINGLE_EDGE = 29;
    constexpr uint8_t SUB_TYPE_BOTH_EDGES = 4;

    constexpr uint8_t TRIGGER_OPENING = 0;
    constexpr uint8_t TRIGGER_CLOSING = 1;

    constexpr uint16_t ADDITIONAL_OBJECT_TIME = 0x8000;

    // Objects of the channel
    constexpr uint8_t OBJECT_VALUE = 0;
    constexpr uint8_t OBJECT_ADDITIONAL = 2;
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void ValueFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                              const uint8_t channel)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    active = false;
    onClosing = false;
    onOpening = false;
    value.clear();
    additional.clear();
    lock.reset();

    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_VALUES)
    {
        return;
    }
    if (!configureTrigger(parameters, channel))
    {
        return;
    }

    value.configure(parameters, channel, VALUE_TYPE_OFFSET, VALUE_OFFSET);
    if (!value.valid())
    {
        return;
    }
    active = true;
    if (parameters.channelWord(channel, TIME_OFFSET) == ADDITIONAL_OBJECT_TIME)
    {
        additional.configure(parameters, channel, ADDITIONAL_TYPE_OFFSET, ADDITIONAL_VALUE_OFFSET);
    }
}

bool ValueFunction::configureTrigger(const ApplicationParameters& parameters, const uint8_t channel)
{
    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    if (subType == SUB_TYPE_BOTH_EDGES)
    {
        onClosing = true;
        onOpening = true;
        return true;
    }
    if (subType != SUB_TYPE_SINGLE_EDGE)
    {
        return false;
    }

    const uint8_t trigger = parameters.channelOctet(channel, TRIGGER_OFFSET);
    onClosing = (trigger == TRIGGER_CLOSING);
    onOpening = (trigger == TRIGGER_OPENING);
    return onClosing || onOpening;
}

void ValueFunction::edge(const Edge input)
{
    if (!active || lock.locked() || (input == Edge::None))
    {
        return;
    }
    if (((input == Edge::Closing) && !onClosing) || ((input == Edge::Opening) && !onOpening))
    {
        return;
    }

    value.send(*comObjects, firstObject + OBJECT_VALUE);
    additional.send(*comObjects, firstObject + OBJECT_ADDITIONAL);
}

void ValueFunction::objectUpdated(const uint8_t channelObject)
{
    if (active && (channelObject == OBJECT_LOCK))
    {
        static_cast<void>(lock.set(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0));
    }
}
