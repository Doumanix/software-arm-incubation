/*
 *  switch_function.cpp - The function "Switch" of an input: switching, toggling and sending the state.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "switch_function.h"

#include "short_long_setting.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t SWITCH_VALUE_OFFSET = 4;       //!< the value that switching sends, the open contact sends
    constexpr uint32_t CLOSED_VALUE_OFFSET = 8;       //!< the value the closed contact sends
    constexpr uint32_t ADDITIONAL_VALUE_OFFSET = 16;  //!< the value the additional object sends when toggling
    constexpr uint32_t VALUE_TYPE_OFFSET = 20;        //!< what the object sends: a fixed value or the toggled one
    constexpr uint32_t CLOSED_VALUE_TYPE_OFFSET = 21; //!< whether the closed contact sends
    constexpr uint32_t ADDITIONAL_TYPE_OFFSET = 23;   //!< setting of the additional object, single edge
    constexpr uint32_t TIME_OFFSET = 30;              //!< 16 bit time: the group control, 8000h: additional object
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;       //!< setting of the additional object, both edges
    constexpr uint32_t TRIGGER_OFFSET = 38;           //!< the edge that triggers
    constexpr uint32_t GROUP_LONG_CODE_OFFSET = 23;       //!< the group "long" sends when this holds the group code
    constexpr uint32_t GROUP_EXTRA_LONG_CODE_OFFSET = 34; //!< the group "extra long" sends when this holds it

    constexpr uint8_t MAIN_TYPE_SWITCH = 0;
    constexpr uint8_t SUB_TYPE_SINGLE_EDGE = 29; //!< switching or toggling on one edge
    constexpr uint8_t SUB_TYPE_BOTH_EDGES = 15;  //!< toggling on both edges

    /// The octet at the offset of the lock is the action when the lock begins (sending the contact state only)
    constexpr bool READ_LOCK_ACTION = true;

    constexpr uint8_t TRIGGER_OPENING = 0;
    constexpr uint8_t TRIGGER_CLOSING = 1;

    constexpr uint8_t VALUE_TYPE_TOGGLE = 2;
    constexpr uint8_t VALUE_TYPE_SWITCH = 4;       //!< also: the open contact sends
    constexpr uint8_t VALUE_TYPE_CLOSED_SENDS = 5; //!< the closed contact sends

    // Any time octets but ADDITIONAL_OBJECT_TIME are a long keypress time of the group control (GroupControl): the
    // object @23 then belongs to that group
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
    constexpr uint8_t OBJECT_LOCK = 5;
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
    toggleState.configure(comObjectsInstance, firstObject + OBJECT_STATUS);
    group.reset();
    sequence.stop();
    lock.reset();

    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_SWITCH)
    {
        return;
    }

    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    if (subType == SUB_TYPE_SINGLE_EDGE)
    {
        configureSingleEdge(parameters, channel);
    }
    else if (subType == SUB_TYPE_BOTH_EDGES)
    {
        configureBothEdges(parameters, channel);
    }
    else
    {
        configureSendState(parameters, channel, subType);
    }
}

void SwitchFunction::configureSingleEdge(const ApplicationParameters& parameters, const uint8_t channel)
{
    if (ShortLongSetting::ownsSingle(parameters, channel, SUB_TYPE_SINGLE_EDGE))
    {
        return; // the codes of the octets belong to "short and long", which sends for the input
    }

    const uint8_t trigger = parameters.channelOctet(channel, TRIGGER_OFFSET);
    if ((trigger != TRIGGER_CLOSING) && (trigger != TRIGGER_OPENING))
    {
        return;
    }

    const uint8_t valueType = parameters.channelOctet(channel, VALUE_TYPE_OFFSET);
    uint8_t additionalType = parameters.channelOctet(channel, ADDITIONAL_TYPE_OFFSET);
    if (parameters.channelWord(channel, TIME_OFFSET) != ADDITIONAL_OBJECT_TIME)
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

    // The group control comes with the long keypress time; the time octets of the additional object exclude it
    if (parameters.channelWord(channel, TIME_OFFSET) != ADDITIONAL_OBJECT_TIME)
    {
        group.configure(*comObjects, parameters, channel, firstObject,
                        {GROUP_LONG_CODE_OFFSET, GROUP_EXTRA_LONG_CODE_OFFSET, KeyAction::Allowed::Group, true});
    }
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

void SwitchFunction::configureSendState(const ApplicationParameters& parameters, const uint8_t channel,
                                        const uint8_t subType)
{
    if (!sequence.configure(parameters, channel, subType, READ_LOCK_ACTION, *this))
    {
        return;
    }

    kind = Kind::SendState;
    closedSends = parameters.channelOctet(channel, CLOSED_VALUE_TYPE_OFFSET) == VALUE_TYPE_CLOSED_SENDS;
    closedValue = parameters.channelOctet(channel, CLOSED_VALUE_OFFSET) != 0;
    openSends = parameters.channelOctet(channel, VALUE_TYPE_OFFSET) == VALUE_TYPE_SWITCH;
    openValue = parameters.channelOctet(channel, SWITCH_VALUE_OFFSET) != 0;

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

void SwitchFunction::start(const bool readStatus, const bool contactClosed)
{
    inputClosed = contactClosed;
    if ((kind == Kind::Toggle) && readStatus)
    {
        toggleState.requestStatus();
    }
    if (kind != Kind::SendState)
    {
        return;
    }

    sequence.start(inputClosed);
}

void SwitchFunction::edge(const Edge input)
{
    if (kind == Kind::None)
    {
        return;
    }
    if (input == Edge::None)
    {
        return;
    }
    inputClosed = (input == Edge::Closing);
    if (lock.locked())
    {
        return; // only the state of the contact is kept, it counts when the lock ends
    }
    if (kind == Kind::SendState)
    {
        sequence.edge(input == Edge::Closing);
        return;
    }
    if (((input == Edge::Closing) && !onClosing) || ((input == Edge::Opening) && !onOpening))
    {
        group.release();
        return;
    }

    if (kind == Kind::Switch)
    {
        send(switchValue);
        startGroup(switchValue);
        return;
    }

    const bool toggled = toggleState.toggle();
    send(toggled);
    startGroup(toggled);
}

void SwitchFunction::startGroup(const bool value)
{
    ValueField sent;
    sent.configureConstant(ValueField::TYPE_BIT_1, value);
    group.setValue(0, sent);
    group.press();
}

void SwitchFunction::sendContactState(const bool closed)
{
    if (closed && closedSends)
    {
        send(closedValue);
    }
    else if (!closed && openSends)
    {
        send(openValue);
    }
}

void SwitchFunction::poll()
{
    group.poll();
    if (kind != Kind::SendState)
    {
        return;
    }

    sequence.poll();
}

void SwitchFunction::objectUpdated(const uint8_t channelObject)
{
    if ((kind == Kind::Toggle) && (channelObject == OBJECT_STATUS))
    {
        toggleState.update();
    }
    if ((kind != Kind::None) && (channelObject == OBJECT_LOCK))
    {
        setLocked(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0);
    }
}

void SwitchFunction::setLocked(const bool newLocked)
{
    if (!lock.set(newLocked))
    {
        return;
    }
    if (lock.locked())
    {
        group.abort(); // a key that is held counts as released, the open stages are dropped
    }
    if (kind != Kind::SendState)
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
