/*
 *  switch_function.cpp - The function "Switch" of an input: switching and toggling.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "switch_function.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t MAIN_TYPE_OFFSET = 1;         //!< the function of the channel
    constexpr uint32_t SUB_TYPE_OFFSET = 3;          //!< the setting of the function
    constexpr uint32_t SWITCH_VALUE_OFFSET = 4;      //!< the value that switching sends
    constexpr uint32_t ADDITIONAL_VALUE_OFFSET = 16; //!< the value the additional object sends when toggling
    constexpr uint32_t VALUE_TYPE_OFFSET = 20;       //!< what the object sends: a fixed value or the toggled one
    constexpr uint32_t TIME_OFFSET = 30;             //!< 16 bit time
    constexpr uint32_t ADDITIONAL_TYPE_OFFSET = 23;  //!< setting of the additional object, single edge
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;      //!< setting of the additional object, both edges
    constexpr uint32_t TRIGGER_OFFSET = 38;          //!< the edge that triggers

    constexpr uint8_t MAIN_TYPE_SWITCH = 0;
    constexpr uint8_t SUB_TYPE_SINGLE_EDGE = 29; //!< switching or toggling on one edge
    constexpr uint8_t SUB_TYPE_BOTH_EDGES = 15;  //!< toggling on both edges

    constexpr uint8_t TRIGGER_OPENING = 0;
    constexpr uint8_t TRIGGER_CLOSING = 1;

    constexpr uint8_t VALUE_TYPE_TOGGLE = 2;
    constexpr uint8_t VALUE_TYPE_SWITCH = 4;

    /// The time octets of a channel with an additional object; any other value is a long keypress time of the
    /// group control, which this firmware does not support: the object @23 then belongs to that group
    constexpr uint16_t NO_LONG_KEYPRESS_TIME = 0x8000;
    constexpr uint8_t ADDITIONAL_NONE = 255;
    constexpr uint8_t ADDITIONAL_SWITCH_SAME = 4;
    constexpr uint8_t ADDITIONAL_SWITCH_INVERTED = 14;
    constexpr uint8_t ADDITIONAL_TOGGLE_INVERTED = 30;
    constexpr uint8_t ADDITIONAL_TOGGLE_FIXED = 31;

    constexpr uint8_t OBJECT_TYPE_SAME = 11;
    constexpr uint8_t OBJECT_TYPE_INVERTED = 12;

    // Objects of the channel
    constexpr uint8_t OBJECT_SWITCH = 0;
    constexpr uint8_t OBJECT_STATUS = 1;
    constexpr uint8_t OBJECT_ADDITIONAL = 2;
} // namespace

void SwitchFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                               const uint8_t channel)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    kind = Kind::None;
    onClosing = false;
    onOpening = false;
    additional = Additional::None;
    toggleState = false;

    if (parameters.channelOctet(channel, MAIN_TYPE_OFFSET) != MAIN_TYPE_SWITCH)
    {
        return;
    }

    const uint8_t subType = parameters.channelOctet(channel, SUB_TYPE_OFFSET);
    if (subType == SUB_TYPE_SINGLE_EDGE)
    {
        configureSingleEdge(parameters, channel);
    }
    else if (subType == SUB_TYPE_BOTH_EDGES)
    {
        configureBothEdges(parameters, channel);
    }
}

void SwitchFunction::configureSingleEdge(const ApplicationParameters& parameters, const uint8_t channel)
{
    const uint8_t trigger = parameters.channelOctet(channel, TRIGGER_OFFSET);
    if ((trigger != TRIGGER_CLOSING) && (trigger != TRIGGER_OPENING))
    {
        return;
    }

    const uint8_t valueType = parameters.channelOctet(channel, VALUE_TYPE_OFFSET);
    uint8_t additionalType = parameters.channelOctet(channel, ADDITIONAL_TYPE_OFFSET);
    if (parameters.channelWord(channel, TIME_OFFSET) != NO_LONG_KEYPRESS_TIME)
    {
        additionalType = ADDITIONAL_NONE;
    }
    if (valueType == VALUE_TYPE_SWITCH)
    {
        kind = Kind::Switch;
        switchValue = parameters.channelOctet(channel, SWITCH_VALUE_OFFSET) != 0;
        if (additionalType == ADDITIONAL_SWITCH_SAME)
        {
            additional = Additional::SameValue;
        }
        else if (additionalType == ADDITIONAL_SWITCH_INVERTED)
        {
            additional = Additional::Inverted;
        }
    }
    else if (valueType == VALUE_TYPE_TOGGLE)
    {
        kind = Kind::Toggle;
        if (additionalType == ADDITIONAL_TOGGLE_FIXED)
        {
            additional = Additional::Fixed;
            additionalValue = parameters.channelOctet(channel, ADDITIONAL_VALUE_OFFSET) != 0;
        }
        else if (additionalType == ADDITIONAL_TOGGLE_INVERTED)
        {
            additional = Additional::Inverted;
        }
    }
    else
    {
        return;
    }

    onClosing = (trigger == TRIGGER_CLOSING);
    onOpening = (trigger == TRIGGER_OPENING);
}

void SwitchFunction::configureBothEdges(const ApplicationParameters& parameters, const uint8_t channel)
{
    kind = Kind::Toggle;
    onClosing = true;
    onOpening = true;

    const uint8_t objectType = parameters.channelOctet(channel, OBJECT_TYPE_OFFSET);
    if (objectType == OBJECT_TYPE_SAME)
    {
        additional = Additional::SameValue;
    }
    else if (objectType == OBJECT_TYPE_INVERTED)
    {
        additional = Additional::Inverted;
    }
}

void SwitchFunction::start(const bool readStatus)
{
    if ((kind == Kind::Toggle) && readStatus)
    {
        comObjects->requestObjectRead(firstObject + OBJECT_STATUS);
    }
}

void SwitchFunction::edge(const Edge input)
{
    if (kind == Kind::None)
    {
        return;
    }
    if (((input == Edge::Closing) && !onClosing) || ((input == Edge::Opening) && !onOpening) || (input == Edge::None))
    {
        return;
    }

    if (kind == Kind::Switch)
    {
        send(switchValue);
        return;
    }

    toggleState = !toggleState;
    send(toggleState);
}

void SwitchFunction::objectUpdated(const uint8_t channelObject)
{
    if ((kind == Kind::Toggle) && (channelObject == OBJECT_STATUS))
    {
        toggleState = comObjects->objectRead(firstObject + OBJECT_STATUS) != 0;
    }
}

void SwitchFunction::send(const bool value)
{
    comObjects->objectWrite(firstObject + OBJECT_SWITCH, value);

    if (additional == Additional::SameValue)
    {
        comObjects->objectWrite(firstObject + OBJECT_ADDITIONAL, value);
    }
    else if (additional == Additional::Inverted)
    {
        comObjects->objectWrite(firstObject + OBJECT_ADDITIONAL, !value);
    }
    else if (additional == Additional::Fixed)
    {
        comObjects->objectWrite(firstObject + OBJECT_ADDITIONAL, additionalValue);
    }
}
