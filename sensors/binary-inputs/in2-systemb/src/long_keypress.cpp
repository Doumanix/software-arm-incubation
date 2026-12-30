/*
 *  long_keypress.cpp - A key that is held: the time for the long keypress of an input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "long_keypress.h"

namespace
{
    // Octet of the general parameters
    constexpr uint32_t BASIC_LONG_KEYPRESS_OFFSET = 4; //!< 16 bit, time for the long keypress of all inputs

    /// The time for the long keypress: 0 takes the basic setting, bit 15 set is milliseconds, else seconds
    constexpr uint16_t BASIC_SETTING = 0;
    constexpr uint16_t MILLISECONDS_Msk = 0x8000;
    constexpr uint16_t TIME_Msk = 0x7FFF;
    constexpr uint32_t MIN_LONG_KEYPRESS_MS = 1; //!< Timeout::start(0) would not start
} // namespace

void LongKeypress::configure(const ApplicationParameters& parameters, const uint8_t channel)
{
    configure(parameters, channel, LONG_KEYPRESS_OFFSET);
}

void LongKeypress::configure(const ApplicationParameters& parameters, const uint8_t channel, const uint32_t timeOffset)
{
    release();
    timeMs = decodeTimeMs(parameters, channel, timeOffset);
}

uint32_t LongKeypress::decodeTimeMs(const ApplicationParameters& parameters, const uint8_t channel,
                                    const uint32_t timeOffset)
{
    uint16_t time = parameters.channelWord(channel, timeOffset);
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

void LongKeypress::press()
{
    pressed = true;
    timer.start(timeMs);
}

void LongKeypress::release()
{
    pressed = false;
    timer.stop();
}

bool LongKeypress::expired()
{
    return pressed && timer.expired();
}
