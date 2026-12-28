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
    constexpr uint32_t LONG_KEYPRESS_OFFSET = 30; //!< 16 bit, time for the long keypress of a channel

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
    release();
    uint16_t time = parameters.channelWord(channel, LONG_KEYPRESS_OFFSET);
    if (time == BASIC_SETTING)
    {
        time = parameters.word(BASIC_LONG_KEYPRESS_OFFSET);
    }

    timeMs = (time & TIME_Msk) * MILLISECONDS_PER_SECOND;
    if ((time & MILLISECONDS_Msk) != 0)
    {
        timeMs = time & TIME_Msk;
    }
    if (timeMs < MIN_LONG_KEYPRESS_MS)
    {
        timeMs = MIN_LONG_KEYPRESS_MS;
    }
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
