/*
 *  switch_pair_function.cpp - The function "Switch" of two inputs as a pair: one input sends ON, the other one OFF.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "switch_pair_function.h"

#include "channel_pair.h"

namespace
{
    // Octets of the parameters of the first channel of a pair
    constexpr uint32_t FIRST_VALUE_OFFSET = 20;       //!< what the first input sends
    constexpr uint32_t SECOND_VALUE_OFFSET = 21;      //!< what the second input sends
    constexpr uint32_t SECOND_ADDITIONAL_OFFSET = 22; //!< what the additional object sends for the second input
    constexpr uint32_t FIRST_ADDITIONAL_OFFSET = 23;  //!< what the additional object sends for the first input
    constexpr uint32_t TIME_OFFSET = 30;              //!< 16 bit time: the group control, 8000h: additional object

    constexpr uint8_t MAIN_TYPE_SWITCH = 0;
    constexpr uint8_t SUB_TYPE_PAIR_FIRST = 25;
    constexpr uint8_t SUB_TYPE_PAIR_SECOND = 26;

    constexpr uint8_t VALUE_OFF = 0;
    constexpr uint8_t VALUE_ON = 1;

    constexpr uint16_t ADDITIONAL_OBJECT_TIME = 0x8000;
    constexpr uint16_t PAIR_ADDITIONAL_OBJECT_TIME = 0x8001;

    // Objects of the channel
    constexpr uint8_t OBJECT_SWITCH = 0;
    constexpr uint8_t OBJECT_ADDITIONAL = 2;
    constexpr uint8_t OBJECT_LOCK = 5;

    bool isSwitchValue(const uint8_t octet)
    {
        return (octet == VALUE_OFF) || (octet == VALUE_ON);
    }
} // namespace

void SwitchPairFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                                   const uint8_t channel, SwitchPairFunction& neighbour)
{
    comObjects = &comObjectsInstance;
    firstObject = pairFirst(channel) * OBJECTS_PER_CHANNEL;
    sendsAdditional = false;
    lock.reset();
    lockHolder = this;
    kind = kindOf(parameters, channel);
    if (kind == Kind::None)
    {
        return;
    }

    // The inputs of a pair use the parameters, the objects and the lock of the first channel
    const uint8_t parameterChannel = pairFirst(channel);
    if (kind == Kind::Second)
    {
        lockHolder = &neighbour;
    }

    if (!trigger.configure(parameters, parameterChannel) || !configureValues(parameters, parameterChannel))
    {
        kind = Kind::None;
        return;
    }
    configureAdditional(parameters, parameterChannel);
}

SwitchPairFunction::Kind SwitchPairFunction::kindOf(const ApplicationParameters& parameters, const uint8_t channel)
{
    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_SWITCH)
    {
        return Kind::None;
    }

    // A pair needs the first input in an even channel and the second input in the next one
    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    const uint16_t partnerSubType = ChannelPair::partnerSetting(parameters, channel, MAIN_TYPE_SWITCH);
    const bool firstChannel = ChannelPair::isFirst(channel);
    if ((subType == SUB_TYPE_PAIR_FIRST) && firstChannel && (partnerSubType == SUB_TYPE_PAIR_SECOND))
    {
        return Kind::First;
    }
    if ((subType == SUB_TYPE_PAIR_SECOND) && !firstChannel && (partnerSubType == SUB_TYPE_PAIR_FIRST))
    {
        return Kind::Second;
    }
    return Kind::None;
}

bool SwitchPairFunction::configureValues(const ApplicationParameters& parameters, const uint8_t channel)
{
    const uint8_t firstValue = parameters.channelOctet(channel, FIRST_VALUE_OFFSET);
    const uint8_t secondValue = parameters.channelOctet(channel, SECOND_VALUE_OFFSET);
    if (!isSwitchValue(firstValue) || !isSwitchValue(secondValue))
    {
        return false;
    }

    value = firstValue;
    if (kind == Kind::Second)
    {
        value = secondValue;
    }
    return true;
}

void SwitchPairFunction::configureAdditional(const ApplicationParameters& parameters, const uint8_t channel)
{
    const uint16_t time = parameters.channelWord(channel, TIME_OFFSET);
    if ((time != ADDITIONAL_OBJECT_TIME) && (time != PAIR_ADDITIONAL_OBJECT_TIME))
    {
        return;
    }

    uint32_t additionalOffset = FIRST_ADDITIONAL_OFFSET;
    if (kind == Kind::Second)
    {
        additionalOffset = SECOND_ADDITIONAL_OFFSET;
    }
    additionalValue = parameters.channelOctet(channel, additionalOffset);
    sendsAdditional = isSwitchValue(additionalValue);
}

void SwitchPairFunction::edge(const Edge input)
{
    if ((kind == Kind::None) || lockHolder->lock.locked() || !trigger.pressing(input))
    {
        return;
    }

    comObjects->objectWrite(firstObject + OBJECT_SWITCH, value);
    if (sendsAdditional)
    {
        comObjects->objectWrite(firstObject + OBJECT_ADDITIONAL, additionalValue);
    }
}

void SwitchPairFunction::objectUpdated(const uint8_t channelObject)
{
    if ((kind != Kind::None) && (channelObject == OBJECT_LOCK) && (lockHolder == this))
    {
        static_cast<void>(lock.set(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0));
    }
}
