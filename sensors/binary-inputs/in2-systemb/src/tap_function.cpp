/*
 *  tap_function.cpp - The function "Values", subfunction "Tap several times", of one input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "tap_function.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t TAP_COUNT_OFFSET = 2;   //!< the most keypresses, minus 1
    constexpr uint32_t FIRST_VALUE_OFFSET = 4; //!< the value of 1 keypress, the next ones follow
    constexpr uint32_t VALUE_STRIDE = 4;       //!< distance of the fields of the values
    constexpr uint32_t LONG_VALUE_OFFSET = 16; //!< the value of the long keypress
    constexpr uint32_t FIRST_TYPE_OFFSET = 20; //!< the type of the value of 1 keypress, the next ones follow
    constexpr uint32_t LONG_TYPE_OFFSET = 23;  //!< the type of the value of the long keypress
    constexpr uint32_t LONG_TIME_OFFSET = 30;  //!< 16 bit, time for the long keypress
    constexpr uint32_t MAX_TIME_OFFSET = 36;   //!< 16 bit, time between two keypresses

    constexpr uint8_t MAIN_TYPE_VALUES = 0;
    constexpr uint8_t SUB_TYPE_COMMON = 27;
    constexpr uint8_t SUB_TYPE_SEPARATE = 28;

    constexpr uint8_t MIN_TAP_COUNT_OCTET = 1; //!< 2 keypresses
    constexpr uint8_t MAX_TAP_COUNT_OCTET = 2; //!< 3 keypresses

    // Objects of the channel
    constexpr uint8_t OBJECT_FIRST_VALUE = 0;
    constexpr uint8_t OBJECT_LONG_VALUE = 3;
    constexpr uint8_t OBJECT_LOCK = 5;
} // namespace

void TapFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                            const uint8_t channel)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    kind = Kind::None;
    hasLong = false;
    lock.reset();
    drop();
    for (ValueField& tap: taps)
    {
        tap.clear();
    }
    longValue.clear();
    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_VALUES)
    {
        return;
    }

    const uint8_t subType = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    const uint8_t tapCount = parameters.channelOctet(channel, TAP_COUNT_OFFSET);
    if (((subType != SUB_TYPE_COMMON) && (subType != SUB_TYPE_SEPARATE)) || (tapCount < MIN_TAP_COUNT_OCTET) ||
        (tapCount > MAX_TAP_COUNT_OCTET) || !trigger.configure(parameters, channel))
    {
        return;
    }

    maxTaps = tapCount + 1;
    for (uint8_t index = 0; index < maxTaps; index++)
    {
        uint32_t typeOffset = FIRST_TYPE_OFFSET;
        if (subType == SUB_TYPE_SEPARATE)
        {
            typeOffset += index;
        }
        taps[index].configure(parameters, channel, typeOffset, FIRST_VALUE_OFFSET + index * VALUE_STRIDE);
    }
    kind = Kind::Common;
    if (subType == SUB_TYPE_SEPARATE)
    {
        kind = Kind::Separate;
    }

    hasLong = ValueField::isValueType(parameters.channelOctet(channel, LONG_TYPE_OFFSET));
    if (hasLong)
    {
        longValue.configure(parameters, channel, LONG_TYPE_OFFSET, LONG_VALUE_OFFSET);
    }
    key.configure(parameters, channel, LONG_TIME_OFFSET);
    maxTimeMs = LongKeypress::decodeTimeMs(parameters, channel, MAX_TIME_OFFSET);
}

void TapFunction::edge(const Edge input)
{
    if (kind == Kind::None)
    {
        return;
    }
    if (trigger.pressing(input))
    {
        press();
    }
    if (trigger.releasing(input))
    {
        release();
    }
}

void TapFunction::press()
{
    key.release();
    if (lock.locked())
    {
        return; // a locked key acts after it is pressed again
    }
    if (hasLong)
    {
        key.press();
        return;
    }
    count();
}

void TapFunction::release()
{
    if (!key.held())
    {
        return; // a key that was held when the lock began, or a long keypress that sent already
    }
    key.release();
    count();
}

void TapFunction::count()
{
    if (counted < maxTaps)
    {
        counted++;
    }
    if ((counted == maxTaps) || decide)
    {
        sendCounted();
        return;
    }
    maxTime.start(maxTimeMs);
}

void TapFunction::sendCounted()
{
    const uint8_t index = counted - 1;
    int object = firstObject + OBJECT_FIRST_VALUE;
    if (kind == Kind::Separate)
    {
        object += index;
    }
    taps[index].send(*comObjects, object);
    drop();
}

void TapFunction::drop()
{
    counted = 0;
    decide = false;
    maxTime.stop();
}

void TapFunction::poll()
{
    if (kind == Kind::None)
    {
        return;
    }
    if (lock.locked())
    {
        key.release();
        drop();
        return;
    }
    if (key.expired())
    {
        key.release(); // the release afterwards sends nothing
        drop();
        longValue.send(*comObjects, firstObject + OBJECT_LONG_VALUE);
        return;
    }
    const bool maxTimePassed = (counted > 0) && maxTime.expired();
    if (maxTimePassed && key.held())
    {
        decide = true; // the result is decided when the key is released or by the long keypress
        return;
    }
    if (maxTimePassed)
    {
        sendCounted();
    }
}

void TapFunction::objectUpdated(const uint8_t channelObject)
{
    if ((kind != Kind::None) && (channelObject == OBJECT_LOCK))
    {
        static_cast<void>(lock.set(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0));
    }
}
