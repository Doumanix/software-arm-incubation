/*
 *  blind_function.cpp - The function "Blinds/Shutter" of an input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "blind_function.h"

namespace
{
    constexpr uint8_t MAIN_TYPE_BLINDS = 2;

    // Settings of the octet CHANNEL_SUB_TYPE_OFFSET: one input that alternates its direction
    constexpr uint8_t SUB_TYPE_ALTERNATING_SHORT_STEP = 4;
    constexpr uint8_t SUB_TYPE_ALTERNATING_SHORT_MOVE = 6;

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
                              const uint8_t channel)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    operation = Operation::None;
    longDone = false;
    key.configure(parameters, channel);
    toggleState.configure(comObjectsInstance, firstObject + OBJECT_STATUS);
    lock.reset();

    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_BLINDS)
    {
        return;
    }

    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    if (subType == SUB_TYPE_ALTERNATING_SHORT_STEP)
    {
        operation = Operation::ShortStep;
    }
    else if (subType == SUB_TYPE_ALTERNATING_SHORT_MOVE)
    {
        operation = Operation::ShortMove;
    }
}

void BlindFunction::start(const bool readStatus)
{
    if (readStatus && (operation != Operation::None))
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
    if (lock.locked())
    {
        return; // a locked key acts after it is pressed again
    }
    key.press();
}

void BlindFunction::release()
{
    actWhenLong(); // the time ends in the same loop pass as the key is released: the keypress is long
    if (!key.held())
    {
        return;
    }

    key.release();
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
    if (!key.held() || longDone || !key.expired())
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

void BlindFunction::objectUpdated(const uint8_t channelObject)
{
    if (operation == Operation::None)
    {
        return;
    }
    if (channelObject == OBJECT_STATUS)
    {
        toggleState.update();
    }
    else if ((channelObject == OBJECT_LOCK) && lock.set(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0))
    {
        key.release(); // a key that is held counts as released
    }
}

void BlindFunction::move()
{
    // The state is the direction of the last move; the first move after the start goes down
    if (toggleState.toggle())
    {
        send(OBJECT_MOVE, DIRECTION_DOWN);
    }
    else
    {
        send(OBJECT_MOVE, DIRECTION_UP);
    }
}

void BlindFunction::step()
{
    // A step does not change the state: after a move down the steps open the slats
    if (toggleState.on())
    {
        send(OBJECT_STEP, DIRECTION_UP);
    }
    else
    {
        send(OBJECT_STEP, DIRECTION_DOWN);
    }
}

void BlindFunction::send(const uint8_t channelObject, const uint8_t value)
{
    comObjects->objectWrite(firstObject + channelObject, value);
}
