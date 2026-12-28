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
    constexpr uint32_t THRESHOLD_OFFSET = 40;       //!< the status of the dim value below which it dims brighter

    constexpr uint8_t MAIN_TYPE_DIMMING = 1;
    constexpr uint8_t SUB_TYPE_SINGLE = 0;
    constexpr uint8_t SUB_TYPE_THRESHOLD = 8;
    constexpr uint8_t SUB_TYPE_PAIR_DARKER = 1;
    constexpr uint8_t SUB_TYPE_PAIR_BRIGHTER = 2;

    /// The dim command is a step code with the direction, 4 bit; 0 stops
    constexpr uint8_t COMMAND_Msk = 0x0F;
    constexpr uint8_t COMMAND_STOP = 0;

    // Objects of the channel
    constexpr uint8_t OBJECT_SWITCH = 0;
    constexpr uint8_t OBJECT_COMMAND = 1;
    constexpr uint8_t OBJECT_STATUS = 2;
    constexpr uint8_t OBJECT_VALUE = 3;
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void DimFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                            const uint8_t channel, DimFunction& neighbourFunction)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    kind = Kind::None;
    lastBrighter = true;
    active = false;
    dimValue = 0;
    neighbour = nullptr;
    lockHolder = this;
    key.configure(parameters, channel);
    toggleState.configure(comObjectsInstance, firstObject + OBJECT_STATUS);
    lock.reset();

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
        commandChannel = pairFirst(channel);
        firstObject = commandChannel * OBJECTS_PER_CHANNEL;
        neighbour = &neighbourFunction;
        if (channel != commandChannel)
        {
            lockHolder = &neighbourFunction;
        }
    }
    darkerCommand = parameters.channelOctet(commandChannel, DARKER_COMMAND_OFFSET) & COMMAND_Msk;
    brighterCommand = parameters.channelOctet(commandChannel, BRIGHTER_COMMAND_OFFSET) & COMMAND_Msk;
}

DimFunction::Kind DimFunction::pairKind(const ApplicationParameters& parameters, const uint8_t channel,
                                        const uint8_t subType)
{
    // A pair needs the opposite setting of dimming in the other channel, else the input stays silent
    const uint8_t partner = pairPartner(channel);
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
    key.release();
    if (lockHolder->lock.locked() || neighbourDimming())
    {
        return; // a locked key acts after it is pressed again, a key does nothing while the other one dims
    }
    key.press();
}

void DimFunction::release()
{
    beginDimmingWhenLong(); // the time ends in the same loop pass as the key is released: the keypress is long
    if (!key.held())
    {
        return;
    }

    key.release();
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
    if (active && !key.held())
    {
        endDimming(); // the key was released
        return;
    }
    beginDimmingWhenLong();
}

void DimFunction::beginDimmingWhenLong()
{
    if (!key.held() || active || !key.expired())
    {
        return;
    }
    if (neighbourDimming())
    {
        key.release(); // the other key dimmed first: this key does nothing, not even when it is released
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
    key.release();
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
