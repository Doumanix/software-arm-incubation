/*
 *  short_long_function.cpp - The function "Switch/Send values short/long" of an input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#include "short_long_function.h"

#include "short_long_setting.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t SHORT_VALUE_OFFSET = 4;   //!< the field of the value of the short keypress
    constexpr uint32_t LONG_VALUE_OFFSET = 16;   //!< the field of the value of the long keypress
    constexpr uint32_t SHORT_ACTION_OFFSET = 20; //!< the code of the short keypress
    constexpr uint32_t LONG_ACTION_OFFSET = 23;  //!< the code of the long keypress

    constexpr uint8_t MAIN_TYPE_SWITCH = 0;

    // Objects of the channel
    constexpr uint8_t OBJECT_SHORT = 0;
    constexpr uint8_t OBJECT_SHORT_STATUS = 1;
    constexpr uint8_t OBJECT_LONG = 2;
    constexpr uint8_t OBJECT_LONG_STATUS = 3;
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void ShortLongFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                                  const uint8_t channel)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    active = false;
    longDone = false;
    lock.reset();
    stages.configure(parameters, channel, false);

    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_SWITCH)
    {
        return;
    }
    if (!ShortLongSetting::ownsSingle(parameters, channel, subType) || !trigger.configure(parameters, channel))
    {
        return;
    }

    active = true;
    shortOnRelease = (subType == ShortLongSetting::SUB_TYPE_RELEASED);
    const uint8_t shortCode = parameters.channelOctet(channel, SHORT_ACTION_OFFSET);
    const uint8_t longCode = parameters.channelOctet(channel, LONG_ACTION_OFFSET);
    shortAction.configure(comObjectsInstance, parameters, channel, shortCode, SHORT_VALUE_OFFSET,
                          KeyAction::Allowed::Keypress, firstObject + OBJECT_SHORT, firstObject + OBJECT_SHORT_STATUS);
    longAction.configure(comObjectsInstance, parameters, channel, longCode, LONG_VALUE_OFFSET,
                         KeyAction::Allowed::Keypress, firstObject + OBJECT_LONG, firstObject + OBJECT_LONG_STATUS);
}

void ShortLongFunction::start(const bool readStatus)
{
    if (active && readStatus)
    {
        shortAction.requestStatus();
        longAction.requestStatus();
    }
}

void ShortLongFunction::edge(const Edge input)
{
    if (!active)
    {
        return;
    }
    if (trigger.pressing(input))
    {
        press();
    }
    else if (trigger.releasing(input))
    {
        release();
    }
}

void ShortLongFunction::press()
{
    stages.release();
    longDone = false;
    if (lock.locked())
    {
        return; // a locked key acts after it is pressed again
    }
    stages.press();
    if (!shortOnRelease)
    {
        shortAction.send(nullptr);
    }
}

void ShortLongFunction::release()
{
    poll(); // the time ends in the same loop pass as the key is released: the keypress is long
    if (!stages.held())
    {
        return;
    }
    stages.release();
    if (shortOnRelease && !longDone)
    {
        shortAction.send(nullptr);
    }
}

void ShortLongFunction::poll()
{
    if (!active || (stages.next() != KeyStages::Stage::Long))
    {
        return;
    }
    longDone = true;
    longAction.send(nullptr);
}

void ShortLongFunction::objectUpdated(const uint8_t channelObject)
{
    if (!active)
    {
        return;
    }
    if (channelObject == OBJECT_SHORT_STATUS)
    {
        shortAction.updateState();
    }
    else if (channelObject == OBJECT_LONG_STATUS)
    {
        longAction.updateState();
    }
    else if (channelObject == OBJECT_LOCK)
    {
        setLocked(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0);
    }
}

void ShortLongFunction::setLocked(const bool newLocked)
{
    if (lock.set(newLocked) && lock.locked())
    {
        stages.release(); // a key that is held counts as released, the open stage is dropped
        longDone = false;
    }
}
