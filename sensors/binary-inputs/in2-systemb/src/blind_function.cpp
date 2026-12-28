/*
 *  blind_function.cpp - The function "Blinds/Shutter" of an input: one input, or two inputs as a pair.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "blind_function.h"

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

    // Objects of the channel
    constexpr uint8_t OBJECT_MOVE = 0;
    constexpr uint8_t OBJECT_STEP = 1;
    constexpr uint8_t OBJECT_STATUS = 2;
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
    const uint8_t partner = pairPartner(channel);
    if (parameters.channelOctet(partner, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_BLINDS)
    {
        return false;
    }
    const uint8_t partnerSubType = parameters.channelOctet(partner, CHANNEL_SUB_TYPE_OFFSET);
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
    longDone = false;
    if (lockHolder->lock.locked() || otherKeyMoves())
    {
        return; // a locked key acts after it is pressed again, a key does nothing while the other one moves
    }
    key.press();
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
    if (!key.held() || moving || longDone || !key.expired())
    {
        return;
    }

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
    if (!alternating)
    {
        send(OBJECT_MOVE, direction);
    }
    else if (toggleState.toggle())
    {
        // The state is the direction of the last move; the first move after the start goes down
        send(OBJECT_MOVE, DIRECTION_DOWN);
    }
    else
    {
        send(OBJECT_MOVE, DIRECTION_UP);
    }
}

void BlindFunction::step()
{
    if (!alternating)
    {
        send(OBJECT_STEP, direction);
    }
    else if (toggleState.on())
    {
        // A step does not change the state: after a move down the steps open the slats
        send(OBJECT_STEP, DIRECTION_UP);
    }
    else
    {
        send(OBJECT_STEP, DIRECTION_DOWN);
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
