/*
 *  switch_function.cpp - The function "Switch" of an input: switching, toggling and sending the state.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "switch_function.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t MAIN_TYPE_OFFSET = 1;          //!< the function of the channel
    constexpr uint32_t SUB_TYPE_OFFSET = 3;           //!< the setting of the function
    constexpr uint32_t SWITCH_VALUE_OFFSET = 4;       //!< the value that switching sends, the open contact sends
    constexpr uint32_t CLOSED_VALUE_OFFSET = 8;       //!< the value the closed contact sends
    constexpr uint32_t ADDITIONAL_VALUE_OFFSET = 16;  //!< the value the additional object sends when toggling
    constexpr uint32_t VALUE_TYPE_OFFSET = 20;        //!< what the object sends: a fixed value or the toggled one
    constexpr uint32_t CLOSED_VALUE_TYPE_OFFSET = 21; //!< whether the closed contact sends
    constexpr uint32_t ADDITIONAL_TYPE_OFFSET = 23;   //!< setting of the additional object, single edge
    constexpr uint32_t TIME_OFFSET = 30;              //!< 16 bit time: the cycle of sending the state, seconds
    constexpr uint32_t OPTIONS_OFFSET = 32;           //!< bit field: cyclic sending, action after bus power return
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;       //!< setting of the additional object, both edges
    constexpr uint32_t DELAY_TIME_OFFSET = 36;        //!< 16 bit send delay
    constexpr uint32_t LOCK_OFFSET = 44;              //!< the action when the lock begins, 255: no lock
    constexpr uint32_t TRIGGER_OFFSET = 38;           //!< the edge that triggers

    constexpr uint8_t MAIN_TYPE_SWITCH = 0;
    constexpr uint8_t SUB_TYPE_SINGLE_EDGE = 29; //!< switching or toggling on one edge
    constexpr uint8_t SUB_TYPE_BOTH_EDGES = 15;  //!< toggling on both edges
    constexpr uint8_t SUB_TYPE_STATE = 5;        //!< sending the contact state, not delayed
    constexpr uint8_t SUB_TYPE_STATE_DELAYED_CLOSED = 8;
    constexpr uint8_t SUB_TYPE_STATE_DELAYED_OPEN = 9;
    constexpr uint8_t SUB_TYPE_STATE_DELAYED_BOTH = 10;

    constexpr uint8_t TRIGGER_OPENING = 0;
    constexpr uint8_t TRIGGER_CLOSING = 1;

    constexpr uint8_t VALUE_TYPE_TOGGLE = 2;
    constexpr uint8_t VALUE_TYPE_SWITCH = 4;       //!< also: the open contact sends
    constexpr uint8_t VALUE_TYPE_CLOSED_SENDS = 5; //!< the closed contact sends

    // Values of the octet at LOCK_OFFSET
    constexpr uint8_t LOCK_NONE = 255; //!< the function has no lock object
    constexpr uint8_t LOCK_SENDS_CLOSED = 1;
    constexpr uint8_t LOCK_SENDS_OPEN = 2;
    constexpr uint8_t LOCK_STOPS_CYCLE = 4; //!< no action, the cyclic sending is not active while locked

    // Bits of the octet at OPTIONS_OFFSET
    constexpr uint8_t CYCLIC_Pos = 7;
    constexpr uint8_t SEND_CLOSED_AT_START_Pos = 5;
    constexpr uint8_t SEND_OPEN_AT_START_Pos = 4;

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
    toggleState = false;
    delay.stop();
    cycle.stop();
    lockEnabled = false;
    locked = false;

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
    else
    {
        configureSendState(parameters, channel, subType);
    }

    if (kind != Kind::None)
    {
        configureLock(parameters, channel);
    }
}

void SwitchFunction::configureLock(const ApplicationParameters& parameters, const uint8_t channel)
{
    const uint8_t lock = parameters.channelOctet(channel, LOCK_OFFSET);
    lockEnabled = (lock != LOCK_NONE);
    if (kind != Kind::SendState)
    {
        return; // switching and toggling have no action when the lock begins
    }
    lockSendsClosed = (lock == LOCK_SENDS_CLOSED);
    lockSendsOpen = (lock == LOCK_SENDS_OPEN);
    lockStopsCycle = (lock == LOCK_STOPS_CYCLE);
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

void SwitchFunction::configureSendState(const ApplicationParameters& parameters, const uint8_t channel,
                                        const uint8_t subType)
{
    if (subType == SUB_TYPE_STATE_DELAYED_BOTH)
    {
        delayClosed = true;
        delayOpen = true;
    }
    else if (subType == SUB_TYPE_STATE_DELAYED_CLOSED)
    {
        delayClosed = true;
        delayOpen = false;
    }
    else if (subType == SUB_TYPE_STATE_DELAYED_OPEN)
    {
        delayClosed = false;
        delayOpen = true;
    }
    else if (subType == SUB_TYPE_STATE)
    {
        delayClosed = false;
        delayOpen = false;
    }
    else
    {
        return;
    }

    kind = Kind::SendState;
    closedSends = parameters.channelOctet(channel, CLOSED_VALUE_TYPE_OFFSET) == VALUE_TYPE_CLOSED_SENDS;
    closedValue = parameters.channelOctet(channel, CLOSED_VALUE_OFFSET) != 0;
    openSends = parameters.channelOctet(channel, VALUE_TYPE_OFFSET) == VALUE_TYPE_SWITCH;
    openValue = parameters.channelOctet(channel, SWITCH_VALUE_OFFSET) != 0;
    delayMs = parameters.channelWord(channel, DELAY_TIME_OFFSET) * MILLISECONDS_PER_SECOND;

    const uint8_t options = parameters.channelOctet(channel, OPTIONS_OFFSET);
    sendClosedAtStart = ApplicationParameters::bitSet(options, SEND_CLOSED_AT_START_Pos);
    sendOpenAtStart = ApplicationParameters::bitSet(options, SEND_OPEN_AT_START_Pos);
    cycleMs = 0;
    if (ApplicationParameters::bitSet(options, CYCLIC_Pos))
    {
        cycleMs = parameters.channelWord(channel, TIME_OFFSET) * MILLISECONDS_PER_SECOND;
    }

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
        comObjects->requestObjectRead(firstObject + OBJECT_STATUS);
    }
    if (kind != Kind::SendState)
    {
        return;
    }

    busClosed = inputClosed;
    if ((inputClosed && sendClosedAtStart) || (!inputClosed && sendOpenAtStart))
    {
        sendState(inputClosed);
    }
    cycle.start(cycleMs);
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
    if (locked)
    {
        return; // only the state of the contact is kept, it counts when the lock ends
    }
    if (kind == Kind::SendState)
    {
        edgeState(input == Edge::Closing);
        return;
    }
    if (((input == Edge::Closing) && !onClosing) || ((input == Edge::Opening) && !onOpening))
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

void SwitchFunction::edgeState(const bool closing)
{
    if (delay.started())
    {
        delay.stop(); // the opposite change within the delay cancels the state that waits
        return;
    }

    const bool delayed = (closing && delayClosed) || (!closing && delayOpen);
    if (delayed && (delayMs != 0))
    {
        pendingClosed = closing;
        delay.start(delayMs);
        return;
    }
    commitState(closing);
}

void SwitchFunction::commitState(const bool closed)
{
    busClosed = closed;
    sendState(closed);
}

void SwitchFunction::sendState(const bool closed)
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
    if (kind != Kind::SendState)
    {
        return;
    }

    if (delay.expired())
    {
        commitState(pendingClosed);
    }
    if (cycle.expired())
    {
        sendState(busClosed);
        cycle.start(cycleMs);
    }
}

void SwitchFunction::objectUpdated(const uint8_t channelObject)
{
    if ((kind == Kind::Toggle) && (channelObject == OBJECT_STATUS))
    {
        toggleState = comObjects->objectRead(firstObject + OBJECT_STATUS) != 0;
    }
    if ((kind != Kind::None) && (channelObject == OBJECT_LOCK))
    {
        setLocked(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0);
    }
}

void SwitchFunction::setLocked(const bool newLocked)
{
    if (!lockEnabled || (newLocked == locked))
    {
        return;
    }
    locked = newLocked;
    if (kind != Kind::SendState)
    {
        return;
    }

    if (!locked)
    {
        busClosed = inputClosed;
        if (lockStopsCycle)
        {
            cycle.start(cycleMs);
        }
        return;
    }

    delay.stop();
    if (lockStopsCycle)
    {
        cycle.stop();
    }
    // The cycle repeats the state the bus knows when the lock begins: the one this action sends or the last one
    if (lockSendsClosed)
    {
        commitState(true);
    }
    else if (lockSendsOpen)
    {
        commitState(false);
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
