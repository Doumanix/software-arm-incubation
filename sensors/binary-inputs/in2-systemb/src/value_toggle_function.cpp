/*
 *  value_toggle_function.cpp - The function "Values", subfunction "Toggle values" and scenes, one input or a pair.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "value_toggle_function.h"

#include "channel_pair.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t PREVIOUS_LONG_ACTION_OFFSET = 22; //!< what the long keypress of the input "previous" does
    constexpr uint32_t LONG_ACTION_OFFSET = 23;          //!< what the long keypress does
    constexpr uint32_t LONG_TIME_OFFSET = 36;            //!< 16 bit, time for the long keypress

    constexpr uint8_t MAIN_TYPE_VALUES = 0;
    constexpr uint8_t SUB_TYPE_SHORT = 1;
    constexpr uint8_t SUB_TYPE_SHORT_OR_LONG = 3;
    constexpr uint8_t SUB_TYPE_PAIR_PREVIOUS = 21; //!< a pair without the long keypress
    constexpr uint8_t SUB_TYPE_PAIR_NEXT = 22;
    constexpr uint8_t SUB_TYPE_PAIR_PREVIOUS_LONG = 19; //!< a pair with the long keypress
    constexpr uint8_t SUB_TYPE_PAIR_NEXT_LONG = 20;

    // The octet at LONG_ACTION_OFFSET
    constexpr uint8_t ACTION_SEND_ZERO = 0;
    constexpr uint8_t ACTION_FIRST_VALUE = 4; //!< 4 to 7: the value 1 to 4
    constexpr uint8_t ACTION_LAST_VALUE = 7;
    constexpr uint8_t ACTION_FIRST_OR_LAST = 13;
    constexpr uint8_t ACTION_OFF = 24;
    constexpr uint8_t ACTION_ON = 25;
    constexpr uint8_t ACTION_SAVE_SCENE = 26;

    // Objects of the channel
    constexpr uint8_t OBJECT_VALUE = 0;
    constexpr uint8_t OBJECT_STATUS = 1;
    constexpr uint8_t OBJECT_ADDITIONAL = 2;
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void ValueToggleFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                                    const uint8_t channel, ValueToggleFunction& neighbour)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    withLong = false;
    lock.reset();
    holder = this;
    values.clear();
    kind = kindOf(parameters, channel);
    if (kind == Kind::None)
    {
        key.release();
        return;
    }

    // The inputs of a pair use the parameters, the objects, the lock and the list of the first channel
    uint8_t parameterChannel = channel;
    const bool pair = isPair();
    if (pair)
    {
        parameterChannel = pairFirst(channel);
        firstObject = parameterChannel * OBJECTS_PER_CHANNEL;
    }
    if (pair && !ChannelPair::isFirst(channel))
    {
        holder = &neighbour;
    }
    const bool triggerKnown = trigger.configure(parameters, parameterChannel);
    if (!triggerKnown || ((holder == this) && !values.configure(parameters, channel)))
    {
        kind = Kind::None;
        key.release();
        return;
    }

    key.configure(parameters, parameterChannel, LONG_TIME_OFFSET);
    uint32_t actionOffset = LONG_ACTION_OFFSET;
    if (kind == Kind::PairPrevious)
    {
        actionOffset = PREVIOUS_LONG_ACTION_OFFSET;
    }
    longAction = parameters.channelOctet(parameterChannel, actionOffset);
}

ValueToggleFunction::Kind ValueToggleFunction::kindOf(const ApplicationParameters& parameters, const uint8_t channel)
{
    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_VALUES)
    {
        return Kind::None;
    }

    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    if ((subType == SUB_TYPE_SHORT) || (subType == SUB_TYPE_SHORT_OR_LONG))
    {
        withLong = (subType == SUB_TYPE_SHORT_OR_LONG);
        return Kind::Single;
    }

    // A pair needs the other direction of the same setting in the other channel, either way round
    const uint16_t partnerSubType = ChannelPair::partnerSetting(parameters, channel, MAIN_TYPE_VALUES);
    if ((subType == SUB_TYPE_PAIR_NEXT) && (partnerSubType == SUB_TYPE_PAIR_PREVIOUS))
    {
        return Kind::PairNext;
    }
    if ((subType == SUB_TYPE_PAIR_PREVIOUS) && (partnerSubType == SUB_TYPE_PAIR_NEXT))
    {
        return Kind::PairPrevious;
    }

    withLong = true;
    if ((subType == SUB_TYPE_PAIR_NEXT_LONG) && (partnerSubType == SUB_TYPE_PAIR_PREVIOUS_LONG))
    {
        return Kind::PairNext;
    }
    if ((subType == SUB_TYPE_PAIR_PREVIOUS_LONG) && (partnerSubType == SUB_TYPE_PAIR_NEXT_LONG))
    {
        return Kind::PairPrevious;
    }
    withLong = false;
    return Kind::None;
}

bool ValueToggleFunction::usable() const
{
    return (kind != Kind::None) && holder->values.valid();
}

bool ValueToggleFunction::isPair() const
{
    return (kind == Kind::PairNext) || (kind == Kind::PairPrevious);
}

void ValueToggleFunction::start(const bool readStatus)
{
    if (readStatus && usable() && (holder == this) && holder->values.hasStatus())
    {
        comObjects->requestObjectRead(firstObject + OBJECT_STATUS);
    }
}

void ValueToggleFunction::edge(const Edge input)
{
    if (!usable())
    {
        return;
    }
    if (trigger.pressing(input))
    {
        press();
    }
    if (trigger.releasing(input))
    {
        release();
    }
}

void ValueToggleFunction::press()
{
    key.release();
    if (holder->lock.locked())
    {
        return; // a locked key acts after it is pressed again
    }
    if (withLong)
    {
        key.press();
        return;
    }
    send(holder->values.step(kind != Kind::PairPrevious));
}

void ValueToggleFunction::release()
{
    if (!key.held())
    {
        return; // a key that was held when the lock began, or a long keypress that acted already
    }
    key.release();
    send(holder->values.step(kind != Kind::PairPrevious));
}

void ValueToggleFunction::poll()
{
    if (!withLong || !usable())
    {
        return;
    }
    if (holder->lock.locked())
    {
        key.release(); // the key of a pair that does not keep the lock
        return;
    }
    if (key.expired())
    {
        key.release(); // the release afterwards sends nothing
        sendLongAction();
    }
}

void ValueToggleFunction::sendLongAction()
{
    ToggleValueList& list = holder->values;
    const bool namesValue = (longAction >= ACTION_FIRST_VALUE) && (longAction <= ACTION_LAST_VALUE);
    const uint8_t namedIndex = static_cast<uint8_t>(longAction - ACTION_FIRST_VALUE);
    if (namesValue && list.hasValue(namedIndex))
    {
        send(list.select(namedIndex));
    }
    else if (longAction == ACTION_FIRST_OR_LAST)
    {
        sendFirstOrLast();
    }
    else if (longAction == ACTION_SEND_ZERO)
    {
        send(list.zero());
    }
    else if ((longAction == ACTION_OFF) || (longAction == ACTION_ON))
    {
        comObjects->objectWrite(firstObject + OBJECT_ADDITIONAL, static_cast<unsigned int>(longAction == ACTION_ON));
    }
    else if (longAction == ACTION_SAVE_SCENE)
    {
        send(list.sceneToSave());
    }
}

void ValueToggleFunction::sendFirstOrLast()
{
    ToggleValueList& list = holder->values;
    uint8_t index = 0;
    if (list.onFirst())
    {
        index = list.lastIndex();
    }
    send(list.select(index));
}

void ValueToggleFunction::send(const ValueField& value)
{
    value.send(*comObjects, firstObject + OBJECT_VALUE);
}

void ValueToggleFunction::setLocked(const bool newLocked)
{
    if (lock.set(newLocked) && lock.locked())
    {
        key.release();
    }
}

void ValueToggleFunction::objectUpdated(const uint8_t channelObject)
{
    if (!usable() || (holder != this))
    {
        return;
    }
    if (channelObject == OBJECT_LOCK)
    {
        setLocked(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0);
        return;
    }
    if ((channelObject == OBJECT_STATUS) && values.hasStatus())
    {
        values.followStatus(*comObjects, firstObject + OBJECT_STATUS);
    }
}
