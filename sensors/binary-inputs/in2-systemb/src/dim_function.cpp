/*
 *  dim_function.cpp - The function "Dimming" of an input: one input, or two inputs as a pair.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "dim_function.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t DARKER_COMMAND_OFFSET = 4;   //!< the dim command "darker"
    constexpr uint32_t BRIGHTER_COMMAND_OFFSET = 8; //!< the dim command "brighter"
    constexpr uint32_t LONG_KEYPRESS_OFFSET = 30;   //!< 16 bit, time for the long keypress
    constexpr uint32_t THRESHOLD_OFFSET = 40;       //!< the status of the dim value below which it dims brighter

    // Octet of the general parameters
    constexpr uint32_t BASIC_LONG_KEYPRESS_OFFSET = 4; //!< 16 bit, time for the long keypress of all inputs

    constexpr uint8_t MAIN_TYPE_DIMMING = 1;
    constexpr uint8_t SUB_TYPE_SINGLE = 0;
    constexpr uint8_t SUB_TYPE_THRESHOLD = 8;
    constexpr uint8_t SUB_TYPE_PAIR_DARKER = 1;
    constexpr uint8_t SUB_TYPE_PAIR_BRIGHTER = 2;

    /// The time for the long keypress: 0 takes the basic setting, bit 15 set is milliseconds, else seconds
    constexpr uint16_t BASIC_SETTING = 0;
    constexpr uint16_t MILLISECONDS_Msk = 0x8000;
    constexpr uint16_t TIME_Msk = 0x7FFF;
    constexpr uint32_t MIN_LONG_KEYPRESS_MS = 1; //!< Timeout::start(0) would not start

    /// The dim command is a step code with the direction, 4 bit; 0 stops
    constexpr uint8_t COMMAND_Msk = 0x0F;
    constexpr uint8_t COMMAND_STOP = 0;

    // Objects of the channel
    constexpr uint8_t OBJECT_SWITCH = 0;
    constexpr uint8_t OBJECT_COMMAND = 1;
    constexpr uint8_t OBJECT_STATUS = 2;
    constexpr uint8_t OBJECT_VALUE = 3;
    constexpr uint8_t OBJECT_LOCK = 5;

    /// The time for the long keypress of @p channel in milliseconds
    uint32_t longKeypressTime(const ApplicationParameters& parameters, const uint8_t channel)
    {
        uint16_t time = parameters.channelWord(channel, LONG_KEYPRESS_OFFSET);
        if (time == BASIC_SETTING)
        {
            time = parameters.word(BASIC_LONG_KEYPRESS_OFFSET);
        }

        uint32_t milliseconds = (time & TIME_Msk) * MILLISECONDS_PER_SECOND;
        if ((time & MILLISECONDS_Msk) != 0)
        {
            milliseconds = time & TIME_Msk;
        }
        if (milliseconds < MIN_LONG_KEYPRESS_MS)
        {
            milliseconds = MIN_LONG_KEYPRESS_MS;
        }
        return milliseconds;
    }
} // namespace

void DimFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                            const uint8_t channel, DimFunction& neighbourFunction)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    kind = Kind::None;
    lastBrighter = true;
    pressed = false;
    active = false;
    dimValue = 0;
    neighbour = nullptr;
    lockHolder = this;
    longKeypress.stop();
    toggleState.configure(comObjectsInstance, firstObject + OBJECT_STATUS);
    lock.configure(LOCK_NONE);

    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_DIMMING)
    {
        return;
    }

    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    if (subType == SUB_TYPE_SINGLE)
    {
        kind = Kind::Single;
    }
    else if (subType == SUB_TYPE_THRESHOLD)
    {
        kind = Kind::SingleThreshold;
        threshold = parameters.channelOctet(channel, THRESHOLD_OFFSET);
    }
    else
    {
        kind = pairKind(parameters, channel, subType);
    }
    if (kind == Kind::None)
    {
        return;
    }

    // The inputs of a pair use the objects, the dim commands and the lock of the first channel
    uint8_t commandChannel = channel;
    if (isPair())
    {
        commandChannel = channel & static_cast<uint8_t>(~PAIR_PARTNER_Msk);
        firstObject = commandChannel * OBJECTS_PER_CHANNEL;
        neighbour = &neighbourFunction;
        if (channel != commandChannel)
        {
            lockHolder = &neighbourFunction;
        }
    }
    darkerCommand = parameters.channelOctet(commandChannel, DARKER_COMMAND_OFFSET) & COMMAND_Msk;
    brighterCommand = parameters.channelOctet(commandChannel, BRIGHTER_COMMAND_OFFSET) & COMMAND_Msk;
    longKeypressMs = longKeypressTime(parameters, channel);
    if (lockHolder == this)
    {
        lock.configure(parameters.channelOctet(channel, CHANNEL_LOCK_OFFSET));
    }
}

DimFunction::Kind DimFunction::pairKind(const ApplicationParameters& parameters, const uint8_t channel,
                                        const uint8_t subType)
{
    // A pair needs the opposite setting of dimming in the other channel, else the input stays silent
    const uint8_t partner = channel ^ PAIR_PARTNER_Msk;
    if (parameters.channelOctet(partner, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_DIMMING)
    {
        return Kind::None;
    }

    const uint8_t partnerSubType = parameters.channelOctet(partner, CHANNEL_SUB_TYPE_OFFSET);
    if ((subType == SUB_TYPE_PAIR_BRIGHTER) && (partnerSubType == SUB_TYPE_PAIR_DARKER))
    {
        return Kind::PairBrighter;
    }
    if ((subType == SUB_TYPE_PAIR_DARKER) && (partnerSubType == SUB_TYPE_PAIR_BRIGHTER))
    {
        return Kind::PairDarker;
    }
    return Kind::None;
}

void DimFunction::start(const bool readStatus)
{
    if (!readStatus || isPair() || (kind == Kind::None))
    {
        return;
    }
    toggleState.requestStatus();
    if (kind == Kind::SingleThreshold)
    {
        comObjects->requestObjectRead(firstObject + OBJECT_VALUE);
    }
}

void DimFunction::edge(const Edge input)
{
    if (kind == Kind::None)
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

void DimFunction::press()
{
    pressed = false;
    if (lockHolder->lock.locked() || neighbourDimming())
    {
        return; // a locked key acts after it is pressed again, a key does nothing while the other one dims
    }
    pressed = true;
    longKeypress.start(longKeypressMs);
}

void DimFunction::release()
{
    beginDimmingWhenLong(); // the time ends in the same loop pass as the key is released: the keypress is long
    if (!pressed)
    {
        return;
    }

    pressed = false;
    longKeypress.stop();
    if (active)
    {
        return; // poll() sends the stop command in the next pass: the dim command is not sent yet when it starts now
    }
    send(OBJECT_SWITCH, switchValue());
}

bool DimFunction::switchValue()
{
    if (kind == Kind::PairBrighter)
    {
        return true;
    }
    if (kind == Kind::PairDarker)
    {
        return false;
    }
    return toggleState.toggle();
}

void DimFunction::poll()
{
    if (kind == Kind::None)
    {
        return;
    }
    if (active && !pressed)
    {
        endDimming(); // the key was released
        return;
    }
    beginDimmingWhenLong();
}

void DimFunction::beginDimmingWhenLong()
{
    if (!pressed || active || !longKeypress.expired())
    {
        return;
    }
    if (neighbourDimming())
    {
        pressed = false; // the other key dimmed first: this key does nothing, not even when it is released
        return;
    }

    active = true;
    const bool dimBrighter = brighter();
    lastBrighter = dimBrighter;
    if (dimBrighter)
    {
        send(OBJECT_COMMAND, brighterCommand);
    }
    else
    {
        send(OBJECT_COMMAND, darkerCommand);
    }
}

bool DimFunction::brighter() const
{
    if (kind == Kind::PairBrighter)
    {
        return true;
    }
    if (kind == Kind::PairDarker)
    {
        return false;
    }
    if (kind == Kind::SingleThreshold)
    {
        return dimValue < threshold;
    }
    if (!toggleState.on())
    {
        return true;
    }
    return !lastBrighter;
}

bool DimFunction::isPair() const
{
    return (kind == Kind::PairBrighter) || (kind == Kind::PairDarker);
}

bool DimFunction::neighbourDimming() const
{
    return (neighbour != nullptr) && neighbour->active;
}

void DimFunction::endDimming()
{
    active = false;
    send(OBJECT_COMMAND, COMMAND_STOP);
}

void DimFunction::abortKey()
{
    pressed = false;
    longKeypress.stop();
    if (active)
    {
        endDimming();
    }
}

void DimFunction::objectUpdated(const uint8_t channelObject)
{
    if (kind == Kind::None)
    {
        return;
    }
    if ((channelObject == OBJECT_STATUS) && !isPair())
    {
        toggleState.update();
    }
    else if ((channelObject == OBJECT_VALUE) && (kind == Kind::SingleThreshold))
    {
        dimValue = static_cast<uint8_t>(comObjects->objectRead(firstObject + OBJECT_VALUE));
    }
    else if ((channelObject == OBJECT_LOCK) && (lockHolder == this))
    {
        setLocked(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0);
    }
}

void DimFunction::setLocked(const bool newLocked)
{
    if (!lock.set(newLocked) || !lock.locked())
    {
        return;
    }

    abortKey();
    if (neighbour != nullptr)
    {
        neighbour->abortKey();
    }
}

void DimFunction::send(const uint8_t channelObject, const uint8_t value)
{
    comObjects->objectWrite(firstObject + channelObject, value);
}
