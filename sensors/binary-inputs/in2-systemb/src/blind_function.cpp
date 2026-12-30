/*
 *  blind_function.cpp - The function "Blinds/Shutter" of an input: one input, or two inputs as a pair.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "blind_function.h"

#include "channel_pair.h"
#include "key_stages.h"

namespace
{
    constexpr uint8_t MAIN_TYPE_BLINDS = 2;

    // Settings of the octet CHANNEL_SUB_TYPE_OFFSET; of two inputs of a pair, one moves up and the other one down
    constexpr uint8_t SUB_TYPE_PAIR_SHORT_STEP_UP = 0;
    constexpr uint8_t SUB_TYPE_PAIR_SHORT_STEP_DOWN = 1;
    constexpr uint8_t SUB_TYPE_PAIR_SHORT_MOVE_UP = 2;
    constexpr uint8_t SUB_TYPE_PAIR_SHORT_MOVE_DOWN = 3;
    constexpr uint8_t SUB_TYPE_ALTERNATING_SHORT_STEP = 4;
    constexpr uint8_t SUB_TYPE_ALTERNATING_SHORT_MOVE = 6;
    constexpr uint8_t SUB_TYPE_PAIR_PRESSED_UP = 8;
    constexpr uint8_t SUB_TYPE_PAIR_PRESSED_DOWN = 9;
    constexpr uint8_t SUB_TYPE_PRESSED_UP = 10;
    constexpr uint8_t SUB_TYPE_PRESSED_DOWN = 11;

    /// The settings of a direction differ in the lowest bit: 0 is up, 1 is down
    constexpr uint8_t DIRECTION_Msk = 1;

    // The values of the objects for the direction
    constexpr uint8_t DIRECTION_UP = 0;
    constexpr uint8_t DIRECTION_DOWN = 1;

    /// The time octets of the extra long keypress that mean there is none
    constexpr uint16_t NO_EXTRA_LONG_KEYPRESS = 0;

    // Objects of the channel
    constexpr uint8_t OBJECT_MOVE = 0;
    constexpr uint8_t OBJECT_STEP = 1;
    constexpr uint8_t OBJECT_STATUS = 2;
    constexpr uint8_t OBJECT_GROUP_MOVE = 3; //!< "Group control: extra long": the same move
    constexpr uint8_t OBJECT_GROUP_STEP = 4; //!< "Group control: extra long": the same step
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void BlindFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                              const uint8_t channel, BlindFunction& neighbourFunction)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    operation = Operation::None;
    alternating = false;
    direction = 0;
    longDone = false;
    moving = false;
    neighbour = nullptr;
    lockHolder = this;
    key.configure(parameters, channel);
    extraKey.configure(parameters, channel, KeyStages::EXTRA_LONG_KEYPRESS_OFFSET);
    extraDue = false;
    groupEnabled = false;
    toggleState.configure(comObjectsInstance, firstObject + OBJECT_STATUS);
    lock.reset();

    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_BLINDS)
    {
        return;
    }

    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    const bool pair = readSetting(subType);
    if (pair && !pairComplete(parameters, channel, subType))
    {
        operation = Operation::None;
    }
    if (operation == Operation::None)
    {
        return;
    }

    direction = subType & DIRECTION_Msk;
    // The ETS writes the time for the extra long keypress of a pair into the first channel only
    uint8_t extraChannel = channel;
    if (pair)
    {
        extraChannel = pairFirst(channel);
    }
    extraKey.configure(parameters, extraChannel, KeyStages::EXTRA_LONG_KEYPRESS_OFFSET);
    groupEnabled = (operation == Operation::ShortStep) &&
                   (parameters.channelWord(extraChannel, KeyStages::EXTRA_LONG_KEYPRESS_OFFSET) !=
                    NO_EXTRA_LONG_KEYPRESS);
    if (pair)
    {
        // The inputs of a pair use the objects and the lock of the first channel
        const uint8_t firstChannel = pairFirst(channel);
        firstObject = firstChannel * OBJECTS_PER_CHANNEL;
        neighbour = &neighbourFunction;
        if (channel != firstChannel)
        {
            lockHolder = &neighbourFunction;
        }
    }
}

bool BlindFunction::readSetting(const uint8_t subType)
{
    switch (subType)
    {
        case SUB_TYPE_PAIR_SHORT_STEP_UP:
        case SUB_TYPE_PAIR_SHORT_STEP_DOWN:
            operation = Operation::ShortStep;
            return true;
        case SUB_TYPE_PAIR_SHORT_MOVE_UP:
        case SUB_TYPE_PAIR_SHORT_MOVE_DOWN:
            operation = Operation::ShortMove;
            return true;
        case SUB_TYPE_PAIR_PRESSED_UP:
        case SUB_TYPE_PAIR_PRESSED_DOWN:
            operation = Operation::PressedMove;
            return true;
        case SUB_TYPE_PRESSED_UP:
        case SUB_TYPE_PRESSED_DOWN:
            operation = Operation::PressedMove;
            return false;
        case SUB_TYPE_ALTERNATING_SHORT_STEP:
            operation = Operation::ShortStep;
            alternating = true;
            return false;
        case SUB_TYPE_ALTERNATING_SHORT_MOVE:
            operation = Operation::ShortMove;
            alternating = true;
            return false;
        default:
            return false;
    }
}

bool BlindFunction::pairComplete(const ApplicationParameters& parameters, const uint8_t channel,
                                 const uint8_t subType)
{
    // A pair needs the other direction of the same setting in the other channel, else the input stays silent
    const uint16_t partnerSubType = ChannelPair::partnerSetting(parameters, channel, MAIN_TYPE_BLINDS);
    if (partnerSubType == ChannelPair::NO_SETTING)
    {
        return false;
    }
    return (subType ^ partnerSubType) == DIRECTION_Msk;
}

void BlindFunction::start(const bool readStatus)
{
    if (readStatus && alternating)
    {
        toggleState.requestStatus();
    }
}

void BlindFunction::edge(const Edge input)
{
    if (operation == Operation::None)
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

void BlindFunction::press()
{
    key.release();
    extraKey.release();
    extraDue = false;
    longDone = false;
    if (lockHolder->lock.locked() || otherKeyMoves())
    {
        return; // a locked key acts after it is pressed again, a key does nothing while the other one moves
    }
    key.press();
    if (groupEnabled)
    {
        extraKey.press();
    }
    if (operation == Operation::PressedMove)
    {
        moving = true;
        move();
    }
}

void BlindFunction::release()
{
    actWhenLong(); // the time ends in the same loop pass as the key is released: the keypress is long
    if (!key.held())
    {
        return;
    }

    key.release();
    extraKey.release();
    extraDue = false;
    if (moving)
    {
        moving = false;
        stop();
        return;
    }
    if (longDone)
    {
        return;
    }
    if (operation == Operation::ShortStep)
    {
        step();
    }
    else
    {
        move();
    }
}

void BlindFunction::poll()
{
    if (operation != Operation::None)
    {
        actWhenLong();
    }
}

void BlindFunction::actWhenLong()
{
    if (!key.held() || moving)
    {
        return;
    }

    if (!longDone && key.expired())
    {
        actLong();
    }

    // The group control sends the same move once the key has been held until the time of the extra long keypress; if
    // that time is not above the one of the long keypress, it waits for the move of the long keypress
    if (groupEnabled && extraKey.expired())
    {
        extraDue = true;
    }
    if (extraDue && longDone)
    {
        extraDue = false;
        send(OBJECT_GROUP_MOVE, lastMove);
    }
}

void BlindFunction::actLong()
{
    longDone = true;
    if (operation == Operation::ShortStep)
    {
        move();
    }
    else
    {
        step();
    }
}

void BlindFunction::abortKey()
{
    key.release();
    extraKey.release();
    extraDue = false;
    if (moving)
    {
        moving = false;
        stop();
    }
}

void BlindFunction::objectUpdated(const uint8_t channelObject)
{
    if (operation == Operation::None)
    {
        return;
    }
    if ((channelObject == OBJECT_STATUS) && alternating)
    {
        toggleState.update();
    }
    else if ((channelObject == OBJECT_LOCK) && (lockHolder == this))
    {
        setLocked(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0);
    }
}

void BlindFunction::setLocked(const bool newLocked)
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

void BlindFunction::move()
{
    lastMove = direction;
    if (alternating)
    {
        // The state is the direction of the last move; the first move after the start goes down
        lastMove = DIRECTION_UP;
        if (toggleState.toggle())
        {
            lastMove = DIRECTION_DOWN;
        }
    }
    send(OBJECT_MOVE, lastMove);
}

void BlindFunction::step()
{
    uint8_t stepDirection = direction;
    if (alternating)
    {
        // A step does not change the state: after a move down the steps open the slats
        stepDirection = DIRECTION_DOWN;
        if (toggleState.on())
        {
            stepDirection = DIRECTION_UP;
        }
    }
    send(OBJECT_STEP, stepDirection);
    if (operation == Operation::ShortStep)
    {
        send(OBJECT_GROUP_STEP, stepDirection); // the group control steps with the short keypress
    }
}

void BlindFunction::stop()
{
    send(OBJECT_STEP, direction);
}

bool BlindFunction::otherKeyMoves() const
{
    return (neighbour != nullptr) && neighbour->moving;
}

void BlindFunction::send(const uint8_t channelObject, const uint8_t value)
{
    comObjects->objectWrite(firstObject + channelObject, value);
}
