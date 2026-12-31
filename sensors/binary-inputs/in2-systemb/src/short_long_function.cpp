/*
 *  short_long_function.cpp - The function "Switch/Send values short/long": one input, or two inputs as a pair.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#include "short_long_function.h"

#include "channel_pair.h"
#include "short_long_setting.h"

namespace
{
    // Octets of the parameters of a channel; a pair keeps the actions of both inputs in the first channel
    constexpr uint32_t SHORT_VALUE_OFFSET = 4;          //!< the field of the value of the short keypress
    constexpr uint32_t SECOND_SHORT_VALUE_OFFSET = 8;   //!< the same, for the second input of a pair
    constexpr uint32_t SECOND_LONG_VALUE_OFFSET = 12;   //!< the field of the value of the long keypress, second input
    constexpr uint32_t LONG_VALUE_OFFSET = 16;          //!< the field of the value of the long keypress
    constexpr uint32_t SHORT_ACTION_OFFSET = 20;        //!< the code of the short keypress
    constexpr uint32_t SECOND_SHORT_ACTION_OFFSET = 21; //!< the same, for the second input of a pair
    constexpr uint32_t SECOND_LONG_ACTION_OFFSET = 22;  //!< the code of the long keypress, second input of a pair
    constexpr uint32_t LONG_ACTION_OFFSET = 23;         //!< the code of the long keypress

    constexpr uint8_t MAIN_TYPE_SWITCH = 0;

    // Objects of the channel
    constexpr uint8_t OBJECT_SHORT = 0;
    constexpr uint8_t OBJECT_SHORT_STATUS = 1;
    constexpr uint8_t OBJECT_LONG = 2;
    constexpr uint8_t OBJECT_LONG_STATUS = 3;
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void ShortLongFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                                  const uint8_t channel, ShortLongFunction& neighbourFunction)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    longDone = false;
    neighbour = nullptr;
    lockHolder = this;
    lock.reset();

    // The inputs of a pair use the parameters, the objects and the lock of the first channel
    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    kind = kindOf(parameters, channel, subType);
    uint8_t parameterChannel = channel;
    if ((kind == Kind::First) || (kind == Kind::Second))
    {
        parameterChannel = pairFirst(channel);
        firstObject = parameterChannel * OBJECTS_PER_CHANNEL;
        neighbour = &neighbourFunction;
    }
    if (kind == Kind::Second)
    {
        lockHolder = &neighbourFunction;
    }
    stages.configure(parameters, parameterChannel, false);
    if ((kind == Kind::None) || !trigger.configure(parameters, parameterChannel))
    {
        kind = Kind::None;
        return;
    }

    shortOnRelease = (subType == ShortLongSetting::SUB_TYPE_RELEASED) ||
                     (subType == ShortLongSetting::SUB_TYPE_PAIR_RELEASED_FIRST) ||
                     (subType == ShortLongSetting::SUB_TYPE_PAIR_RELEASED_SECOND);
    configureActions(comObjectsInstance, parameters, parameterChannel);
    longIgnored = shortOnRelease && !hasLongAction(parameters, parameterChannel);
    if (kind == Kind::Second)
    {
        // The two inputs toggle the same states
        shortAction.shareStateOf(neighbourFunction.shortAction);
        longAction.shareStateOf(neighbourFunction.longAction);
    }
}

ShortLongFunction::Kind ShortLongFunction::kindOf(const ApplicationParameters& parameters, const uint8_t channel,
                                                  const uint8_t subType)
{
    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_SWITCH)
    {
        return Kind::None;
    }
    if (ShortLongSetting::ownsSingle(parameters, channel, subType))
    {
        return Kind::Single;
    }

    PairRole role =
            ChannelPair::roleOf(parameters, channel, MAIN_TYPE_SWITCH, ShortLongSetting::SUB_TYPE_PAIR_RELEASED_FIRST,
                                ShortLongSetting::SUB_TYPE_PAIR_RELEASED_SECOND);
    if ((role == PairRole::None) && ShortLongSetting::ownsPressedPair(parameters, pairFirst(channel)))
    {
        role = ChannelPair::roleOf(parameters, channel, MAIN_TYPE_SWITCH, ShortLongSetting::SUB_TYPE_PAIR_PRESSED_FIRST,
                                   ShortLongSetting::SUB_TYPE_PAIR_PRESSED_SECOND);
    }
    if (role == PairRole::First)
    {
        return Kind::First;
    }
    if (role == PairRole::Second)
    {
        return Kind::Second;
    }
    return Kind::None;
}

bool ShortLongFunction::hasLongAction(const ApplicationParameters& parameters, const uint8_t parameterChannel) const
{
    const bool ownNone = parameters.channelOctet(parameterChannel, LONG_ACTION_OFFSET) == KeyAction::CODE_NONE;
    if (kind == Kind::Single)
    {
        return !ownNone;
    }
    // The inputs of a pair lose the long keypress together, only if neither has a long action
    const bool otherNone = parameters.channelOctet(parameterChannel, SECOND_LONG_ACTION_OFFSET) == KeyAction::CODE_NONE;
    return !(ownNone && otherNone);
}

void ShortLongFunction::configureActions(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                                         const uint8_t parameterChannel)
{
    uint32_t shortOffset = SHORT_ACTION_OFFSET;
    uint32_t shortValueOffset = SHORT_VALUE_OFFSET;
    uint32_t longOffset = LONG_ACTION_OFFSET;
    uint32_t longValueOffset = LONG_VALUE_OFFSET;
    if (kind == Kind::Second)
    {
        shortOffset = SECOND_SHORT_ACTION_OFFSET;
        shortValueOffset = SECOND_SHORT_VALUE_OFFSET;
        longOffset = SECOND_LONG_ACTION_OFFSET;
        longValueOffset = SECOND_LONG_VALUE_OFFSET;
    }
    const uint8_t shortCode = parameters.channelOctet(parameterChannel, shortOffset);
    const uint8_t longCode = parameters.channelOctet(parameterChannel, longOffset);
    shortAction.configure(comObjectsInstance, parameters, parameterChannel, shortCode, shortValueOffset,
                          KeyAction::Allowed::Keypress, firstObject + OBJECT_SHORT, firstObject + OBJECT_SHORT_STATUS);
    longAction.configure(comObjectsInstance, parameters, parameterChannel, longCode, longValueOffset,
                         KeyAction::Allowed::Keypress, firstObject + OBJECT_LONG, firstObject + OBJECT_LONG_STATUS);
}

void ShortLongFunction::start(const bool readStatus)
{
    // The first input of a pair asks for the states of both
    if (((kind == Kind::Single) || (kind == Kind::First)) && readStatus)
    {
        shortAction.requestStatus();
        longAction.requestStatus();
    }
}

void ShortLongFunction::edge(const Edge input)
{
    if (kind == Kind::None)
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
    if (lockHolder->lock.locked())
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
    if ((kind == Kind::None) || longIgnored || (stages.next() != KeyStages::Stage::Long))
    {
        return;
    }
    longDone = true;
    longAction.send(nullptr);
}

void ShortLongFunction::objectUpdated(const uint8_t channelObject)
{
    // The objects of a pair are those of the first channel, the second input never gets their updates
    if ((kind == Kind::None) || (kind == Kind::Second))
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

void ShortLongFunction::abortKey()
{
    stages.release(); // a key that is held counts as released, the open stage is dropped
    longDone = false;
}
