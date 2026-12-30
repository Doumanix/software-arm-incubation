/*
 *  key_stages.cpp - The stages of a key that is held: the long and the extra long keypress of an input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#include "key_stages.h"

namespace
{
    constexpr uint16_t NO_EXTRA_LONG_KEYPRESS = 0;
} // namespace

void KeyStages::configure(const ApplicationParameters& parameters, const uint8_t channel, const bool withExtraLong)
{
    longTime.configure(parameters, channel);
    extraLongTime.configure(parameters, channel, EXTRA_LONG_KEYPRESS_OFFSET);
    const uint16_t extraLongTimeOctets = parameters.channelWord(channel, EXTRA_LONG_KEYPRESS_OFFSET);
    hasExtraLong = withExtraLong && (extraLongTimeOctets != NO_EXTRA_LONG_KEYPRESS);
}

void KeyStages::press()
{
    longTime.press();
    extraLongTime.press();
}

void KeyStages::release()
{
    longTime.release();
    extraLongTime.release();
}

KeyStages::Stage KeyStages::next()
{
    if (longTime.expired())
    {
        return Stage::Long;
    }
    if (hasExtraLong && extraLongTime.expired())
    {
        return Stage::ExtraLong;
    }
    return Stage::None;
}
