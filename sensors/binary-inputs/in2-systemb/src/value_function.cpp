/*
 *  value_function.cpp - The function "Values" of an input: send a value when the contact changes.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "value_function.h"

#include "channel_pair.h"
#include "short_long_setting.h"

namespace
{
    // Octets of the parameters of a channel; a pair keeps the values of both inputs in the first channel
    constexpr uint32_t VALUE_OFFSET = 4;                    //!< the value of object 0
    constexpr uint32_t SECOND_VALUE_OFFSET = 8;             //!< the value of the second input of a pair
    constexpr uint32_t SECOND_ADDITIONAL_VALUE_OFFSET = 12; //!< the additional value of the second input of a pair
    constexpr uint32_t ADDITIONAL_VALUE_OFFSET = 16;        //!< the value of the additional object
    constexpr uint32_t VALUE_TYPE_OFFSET = 20;              //!< the type of the value of object 0
    constexpr uint32_t SECOND_VALUE_TYPE_OFFSET = 21;       //!< the type of the value of the second input of a pair
    constexpr uint32_t SECOND_ADDITIONAL_TYPE_OFFSET = 22;  //!< the type of its additional value
    constexpr uint32_t ADDITIONAL_TYPE_OFFSET = 23;         //!< the type of the value of the additional object
    constexpr uint32_t TIME_OFFSET = 30;    //!< 16 bit time: the group control, 8000h: additional object
    constexpr uint32_t EXTRA_LONG_CODE_OFFSET = 34;        //!< the group "extra long" of the first or only input
    constexpr uint32_t SECOND_EXTRA_LONG_CODE_OFFSET = 35; //!< the group "extra long" of the second input
    constexpr uint32_t TRIGGER_OFFSET = 38; //!< the contact change that sends

    constexpr uint8_t MAIN_TYPE_VALUES = 0;
    constexpr uint8_t SUB_TYPE_SINGLE_EDGE = 29;
    constexpr uint8_t SUB_TYPE_BOTH_EDGES = 4;
    constexpr uint8_t SUB_TYPE_PAIR_FIRST = 25;
    constexpr uint8_t SUB_TYPE_PAIR_SECOND = 26;

    constexpr uint8_t TRIGGER_OPENING = 0;
    constexpr uint8_t TRIGGER_CLOSING = 1;

    // Objects of the channel
    constexpr uint8_t OBJECT_VALUE = 0;
    constexpr uint8_t OBJECT_ADDITIONAL = 2;
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void ValueFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                              const uint8_t channel, ValueFunction& neighbour)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    onClosing = false;
    onOpening = false;
    value.clear();
    additional.clear();
    group.reset();
    lock.reset();
    lockHolder = this;
    kind = kindOf(parameters, channel);
    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    if ((kind == Kind::Single) && ShortLongSetting::ownsSingle(parameters, channel, subType))
    {
        kind = Kind::None; // the codes of the octets belong to "short and long", which sends for the input
    }
    if (kind == Kind::None)
    {
        return;
    }

    // The inputs of a pair use the parameters, the objects and the lock of the first channel
    uint8_t parameterChannel = channel;
    if (isPair())
    {
        parameterChannel = pairFirst(channel);
        firstObject = parameterChannel * OBJECTS_PER_CHANNEL;
    }
    if (kind == Kind::PairSecond)
    {
        lockHolder = &neighbour;
    }

    if (!configureTrigger(parameters, parameterChannel))
    {
        kind = Kind::None;
        return;
    }
    configureValues(parameters, parameterChannel);
    configureGroup(parameters, parameterChannel);
}

ValueFunction::Kind ValueFunction::kindOf(const ApplicationParameters& parameters, const uint8_t channel)
{
    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_VALUES)
    {
        return Kind::None;
    }

    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    if ((subType == SUB_TYPE_SINGLE_EDGE) || (subType == SUB_TYPE_BOTH_EDGES))
    {
        return Kind::Single;
    }

    if (ShortLongSetting::ownsPressedPair(parameters, pairFirst(channel)))
    {
        return Kind::None; // the codes of the octets belong to "short and long", which sends for the input
    }
    const PairRole role =
            ChannelPair::roleOf(parameters, channel, MAIN_TYPE_VALUES, SUB_TYPE_PAIR_FIRST, SUB_TYPE_PAIR_SECOND);
    if (role == PairRole::First)
    {
        return Kind::PairFirst;
    }
    if (role == PairRole::Second)
    {
        return Kind::PairSecond;
    }
    return Kind::None;
}

bool ValueFunction::configureTrigger(const ApplicationParameters& parameters, const uint8_t channel)
{
    if (parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET) == SUB_TYPE_BOTH_EDGES)
    {
        onClosing = true;
        onOpening = true;
        return true;
    }

    const uint8_t trigger = parameters.channelOctet(channel, TRIGGER_OFFSET);
    onClosing = (trigger == TRIGGER_CLOSING);
    onOpening = (trigger == TRIGGER_OPENING);
    return onClosing || onOpening;
}

void ValueFunction::configureValues(const ApplicationParameters& parameters, const uint8_t channel)
{
    uint32_t typeOffset = VALUE_TYPE_OFFSET;
    uint32_t valueOffset = VALUE_OFFSET;
    uint32_t additionalTypeOffset = ADDITIONAL_TYPE_OFFSET;
    uint32_t additionalValueOffset = ADDITIONAL_VALUE_OFFSET;
    if (kind == Kind::PairSecond)
    {
        typeOffset = SECOND_VALUE_TYPE_OFFSET;
        valueOffset = SECOND_VALUE_OFFSET;
        additionalTypeOffset = SECOND_ADDITIONAL_TYPE_OFFSET;
        additionalValueOffset = SECOND_ADDITIONAL_VALUE_OFFSET;
    }
    value.configure(parameters, channel, typeOffset, valueOffset);

    const uint16_t time = parameters.channelWord(channel, TIME_OFFSET);
    const bool pairTime = isPair() && (time == PAIR_ADDITIONAL_OBJECT_TIME);
    if ((time == ADDITIONAL_OBJECT_TIME) || pairTime)
    {
        additional.configure(parameters, channel, additionalTypeOffset, additionalValueOffset);
    }
}

void ValueFunction::configureGroup(const ApplicationParameters& parameters, const uint8_t channel)
{
    const uint16_t time = parameters.channelWord(channel, TIME_OFFSET);
    const bool pairTime = isPair() && (time == PAIR_ADDITIONAL_OBJECT_TIME);
    const bool bothEdges = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET) == SUB_TYPE_BOTH_EDGES;
    if (bothEdges || (time == ADDITIONAL_OBJECT_TIME) || pairTime)
    {
        return; // no group control for both contact changes, and the time octets of the additional object exclude it
    }

    // The group codes of a pair name the value of the first input (4) and of the second input (5)
    GroupControl::Setup setup = {ADDITIONAL_TYPE_OFFSET, EXTRA_LONG_CODE_OFFSET, KeyAction::Allowed::Group, !isPair()};
    if (kind == Kind::PairSecond)
    {
        setup.longCodeOffset = SECOND_ADDITIONAL_TYPE_OFFSET;
        setup.extraCodeOffset = SECOND_EXTRA_LONG_CODE_OFFSET;
    }
    group.configure(*comObjects, parameters, channel, firstObject, setup);

    ValueField firstValue;
    firstValue.configure(parameters, channel, VALUE_TYPE_OFFSET, VALUE_OFFSET);
    group.setValue(0, firstValue);
    if (isPair())
    {
        ValueField secondValue;
        secondValue.configure(parameters, channel, SECOND_VALUE_TYPE_OFFSET, SECOND_VALUE_OFFSET);
        group.setValue(1, secondValue);
    }
}

bool ValueFunction::isPair() const
{
    return (kind == Kind::PairFirst) || (kind == Kind::PairSecond);
}

void ValueFunction::edge(const Edge input)
{
    // An input without a type for its value sends nothing, also not its additional value: the same octets of another
    // function (the additional object of "Switch") would look like one
    if ((kind == Kind::None) || !value.valid() || lockHolder->lock.locked() || (input == Edge::None))
    {
        return;
    }
    if (((input == Edge::Closing) && !onClosing) || ((input == Edge::Opening) && !onOpening))
    {
        group.release();
        return;
    }

    value.send(*comObjects, firstObject + OBJECT_VALUE);
    additional.send(*comObjects, firstObject + OBJECT_ADDITIONAL);
    group.press();
}

void ValueFunction::poll()
{
    if (kind == Kind::None)
    {
        return;
    }
    if (lockHolder->lock.locked())
    {
        group.abort(); // a key that is held counts as released, the open stages are dropped
        return;
    }
    group.poll();
}

void ValueFunction::objectUpdated(const uint8_t channelObject)
{
    if ((kind != Kind::None) && (channelObject == OBJECT_LOCK) && (lockHolder == this))
    {
        static_cast<void>(lock.set(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0));
    }
}
