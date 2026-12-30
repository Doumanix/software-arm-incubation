/*
 *  group_control.cpp - The group control of an input: what a key that is held sends after the time of the long and
 *                      of the extra long keypress.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#include "group_control.h"

namespace
{
    // Objects of the channel
    constexpr uint8_t OBJECT_LONG = 2;
    constexpr uint8_t OBJECT_EXTRA_LONG = 4;
    constexpr int NO_STATUS_OBJECT = 0;     //!< the group codes have no status object
    constexpr uint32_t NO_VALUE_OFFSET = 0; //!< the group codes have no field of a value
} // namespace

void GroupControl::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                             const uint8_t channel, const int firstObject, const Setup& setup)
{
    comObjects = &comObjectsInstance;
    for (ValueField& value: values)
    {
        value.clear();
    }

    const uint8_t longCode = parameters.channelOctet(channel, setup.longCodeOffset);
    const uint8_t extraCode = parameters.channelOctet(channel, setup.extraCodeOffset);
    longAction.configure(comObjectsInstance, parameters, channel, longCode, NO_VALUE_OFFSET, setup.allowed,
                         firstObject + OBJECT_LONG, NO_STATUS_OBJECT);
    extraAction.configure(comObjectsInstance, parameters, channel, extraCode, NO_VALUE_OFFSET, setup.allowed,
                          firstObject + OBJECT_EXTRA_LONG, NO_STATUS_OBJECT);
    const bool longSends = longAction.sends();
    const bool extraSends = extraAction.sends() && (longSends || !setup.extraNeedsLong);
    enabled = longSends || extraSends;
    stages.configure(parameters, channel, extraSends);
}

void GroupControl::setValue(const uint8_t input, const ValueField& value)
{
    if (input < KeyAction::GROUP_INPUTS)
    {
        values[input] = value;
    }
}

void GroupControl::press()
{
    stages.release();
    if (enabled)
    {
        stages.press();
    }
}

void GroupControl::release()
{
    poll(); // the time ends in the same loop pass as the key is released: the stage is reached
    stages.release();
}

void GroupControl::abort()
{
    stages.release();
}

void GroupControl::poll()
{
    if (!enabled)
    {
        return;
    }
    KeyStages::Stage stage = stages.next();
    while (stage != KeyStages::Stage::None)
    {
        if (stage == KeyStages::Stage::Long)
        {
            longAction.send(values);
        }
        else
        {
            extraAction.send(values);
        }
        stage = stages.next();
    }
}

void GroupControl::reset()
{
    enabled = false;
    stages.release();
}
