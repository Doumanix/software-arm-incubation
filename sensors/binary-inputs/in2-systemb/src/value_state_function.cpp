/*
 *  value_state_function.cpp - The function "Values" of an input: send a value for the state of the contact.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "value_state_function.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t OPEN_VALUE_OFFSET = 4;         //!< the value the open contact sends
    constexpr uint32_t CLOSED_VALUE_OFFSET = 8;       //!< the value the closed contact sends
    constexpr uint32_t OPEN_VALUE_TYPE_OFFSET = 20;   //!< the type of the value the open contact sends
    constexpr uint32_t CLOSED_VALUE_TYPE_OFFSET = 21; //!< the type of the value the closed contact sends

    constexpr uint8_t MAIN_TYPE_VALUES = 0;

    /// The octet at the offset of the lock is not the action when the lock begins, there is no action
    constexpr bool READ_LOCK_ACTION = false;

    // Objects of the channel
    constexpr uint8_t OBJECT_VALUE = 0;
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void ValueStateFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                                   const uint8_t channel)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    active = false;
    sequence.stop();
    lock.reset();
    closedValue.clear();
    openValue.clear();

    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_VALUES)
    {
        return;
    }

    closedValue.configure(parameters, channel, CLOSED_VALUE_TYPE_OFFSET, CLOSED_VALUE_OFFSET);
    openValue.configure(parameters, channel, OPEN_VALUE_TYPE_OFFSET, OPEN_VALUE_OFFSET);
    if (!closedValue.valid() || !openValue.valid())
    {
        return;
    }

    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    active = sequence.configure(parameters, channel, subType, READ_LOCK_ACTION, *this);
}

void ValueStateFunction::start(const bool contactClosed)
{
    inputClosed = contactClosed;
    if (active)
    {
        sequence.start(contactClosed);
    }
}

void ValueStateFunction::edge(const Edge input)
{
    if (!active || (input == Edge::None))
    {
        return;
    }
    inputClosed = (input == Edge::Closing);
    if (lock.locked())
    {
        return; // only the state of the contact is kept, it counts when the lock ends
    }
    sequence.edge(inputClosed);
}

void ValueStateFunction::poll()
{
    if (active)
    {
        sequence.poll();
    }
}

void ValueStateFunction::objectUpdated(const uint8_t channelObject)
{
    if (active && (channelObject == OBJECT_LOCK))
    {
        setLocked(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0);
    }
}

void ValueStateFunction::setLocked(const bool newLocked)
{
    if (!lock.set(newLocked))
    {
        return;
    }
    if (lock.locked())
    {
        sequence.lockBegins();
        return;
    }
    sequence.lockEnds(inputClosed);
}

void ValueStateFunction::sendContactState(const bool closed)
{
    if (closed)
    {
        closedValue.send(*comObjects, firstObject + OBJECT_VALUE);
        return;
    }
    openValue.send(*comObjects, firstObject + OBJECT_VALUE);
}
