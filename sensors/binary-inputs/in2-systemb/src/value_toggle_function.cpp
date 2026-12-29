/*
 *  value_toggle_function.cpp - The function "Values", subfunction "Toggle values" and scenes, of one input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "value_toggle_function.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t LONG_ACTION_OFFSET = 23; //!< what the long keypress does
    constexpr uint32_t LONG_TIME_OFFSET = 36;   //!< 16 bit, time for the long keypress

    constexpr uint8_t MAIN_TYPE_VALUES = 0;
    constexpr uint8_t SUB_TYPE_SHORT = 1;
    constexpr uint8_t SUB_TYPE_SHORT_OR_LONG = 3;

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
                                    const uint8_t channel)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    kind = Kind::None;
    lock.reset();
    key.configure(parameters, channel, LONG_TIME_OFFSET);
    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_VALUES)
    {
        return;
    }

    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    if ((subType != SUB_TYPE_SHORT) && (subType != SUB_TYPE_SHORT_OR_LONG))
    {
        return;
    }
    if (!trigger.configure(parameters, channel) || !values.configure(parameters, channel))
    {
        return;
    }

    kind = Kind::Short;
    if (subType == SUB_TYPE_SHORT_OR_LONG)
    {
        kind = Kind::ShortOrLong;
        longAction = parameters.channelOctet(channel, LONG_ACTION_OFFSET);
    }
}

void ValueToggleFunction::start(const bool readStatus)
{
    if (readStatus && (kind != Kind::None) && values.hasStatus())
    {
        comObjects->requestObjectRead(firstObject + OBJECT_STATUS);
    }
}

void ValueToggleFunction::edge(const Edge input)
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
        release();
    }
}

void ValueToggleFunction::press()
{
    key.release();
    if (lock.locked())
    {
        return; // a locked key acts after it is pressed again
    }
    if (kind == Kind::Short)
    {
        send(values.step(true));
        return;
    }
    key.press();
}

void ValueToggleFunction::release()
{
    if (!key.held())
    {
        return; // a key that was held when the lock began, or a long keypress that acted already
    }
    key.release();
    send(values.step(true));
}

void ValueToggleFunction::poll()
{
    if (kind != Kind::ShortOrLong)
    {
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
    if ((longAction >= ACTION_FIRST_VALUE) && (longAction <= ACTION_LAST_VALUE))
    {
        const uint8_t index = static_cast<uint8_t>(longAction - ACTION_FIRST_VALUE);
        if (values.hasValue(index))
        {
            send(values.select(index));
        }
    }
    else if (longAction == ACTION_FIRST_OR_LAST)
    {
        uint8_t index = 0;
        if (values.onFirst())
        {
            index = values.lastIndex();
        }
        send(values.select(index));
    }
    else if (longAction == ACTION_SEND_ZERO)
    {
        send(values.zero());
    }
    else if ((longAction == ACTION_OFF) || (longAction == ACTION_ON))
    {
        comObjects->objectWrite(firstObject + OBJECT_ADDITIONAL, static_cast<unsigned int>(longAction == ACTION_ON));
    }
    else if (longAction == ACTION_SAVE_SCENE)
    {
        send(values.sceneToSave());
    }
}

void ValueToggleFunction::send(const ValueField& value)
{
    value.send(*comObjects, firstObject + OBJECT_VALUE);
}

void ValueToggleFunction::objectUpdated(const uint8_t channelObject)
{
    if (kind == Kind::None)
    {
        return;
    }
    if (channelObject == OBJECT_LOCK)
    {
        if (lock.set(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0) && lock.locked())
        {
            key.release();
        }
        return;
    }
    if ((channelObject == OBJECT_STATUS) && values.hasStatus())
    {
        values.followStatus(*comObjects, firstObject + OBJECT_STATUS);
    }
}
