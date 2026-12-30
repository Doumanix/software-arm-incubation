/*
 *  short_long_setting.cpp - Which function owns an input that is set to "Switch/Send values short/long".
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#include "short_long_setting.h"

#include "key_action.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t SHORT_ACTION_OFFSET = 20;
    constexpr uint32_t SECOND_SHORT_ACTION_OFFSET = 21;
    constexpr uint32_t SECOND_LONG_ACTION_OFFSET = 22;
    constexpr uint32_t LONG_ACTION_OFFSET = 23;
    constexpr uint32_t TIME_OFFSET = 30;
} // namespace

bool ShortLongSetting::ownsSingle(const ApplicationParameters& parameters, const uint8_t channel, const uint8_t subType)
{
    if (subType == SUB_TYPE_RELEASED)
    {
        return true;
    }
    if ((subType != SUB_TYPE_PRESSED) || (parameters.channelWord(channel, TIME_OFFSET) == ADDITIONAL_OBJECT_TIME))
    {
        return false;
    }

    // The codes 0, 1 and 255 of the short keypress only exist here; the other codes of a short keypress are also
    // those of the group control, there the code of the long keypress decides
    const uint8_t shortCode = parameters.channelOctet(channel, SHORT_ACTION_OFFSET);
    if ((shortCode == KeyAction::CODE_OFF) || (shortCode == KeyAction::CODE_ON) || (shortCode == KeyAction::CODE_NONE))
    {
        return true;
    }
    const uint8_t longCode = parameters.channelOctet(channel, LONG_ACTION_OFFSET);
    return KeyAction::isKeypressCode(shortCode) && KeyAction::isKeypressCode(longCode);
}

bool ShortLongSetting::ownsPressedPair(const ApplicationParameters& parameters, const uint8_t firstChannel)
{
    const uint16_t time = parameters.channelWord(firstChannel, TIME_OFFSET);
    if ((time == ADDITIONAL_OBJECT_TIME) || (time == PAIR_ADDITIONAL_OBJECT_TIME))
    {
        return false;
    }

    const uint8_t firstShort = parameters.channelOctet(firstChannel, SHORT_ACTION_OFFSET);
    const uint8_t secondShort = parameters.channelOctet(firstChannel, SECOND_SHORT_ACTION_OFFSET);
    if (!isOwnCode(firstShort) || !isOwnCode(secondShort))
    {
        return false;
    }

    // "Switch" and "Send values" have no other long keypress than OFF, ON and nothing, and than the group codes
    const uint8_t firstLong = parameters.channelOctet(firstChannel, LONG_ACTION_OFFSET);
    const uint8_t secondLong = parameters.channelOctet(firstChannel, SECOND_LONG_ACTION_OFFSET);
    const bool switchPair =
            isBit(firstShort) && isBit(secondShort) && isBitOrNone(firstLong) && isBitOrNone(secondLong);
    const bool valuesPair =
            isValue(firstShort) && isValue(secondShort) && isGroupOrNone(firstLong) && isGroupOrNone(secondLong);
    return !switchPair && !valuesPair;
}

bool ShortLongSetting::isOwnCode(const uint8_t code)
{
    return KeyAction::isKeypressCode(code) || (code == KeyAction::CODE_NONE);
}

bool ShortLongSetting::isBit(const uint8_t code)
{
    return (code == KeyAction::CODE_OFF) || (code == KeyAction::CODE_ON);
}

bool ShortLongSetting::isBitOrNone(const uint8_t code)
{
    return isBit(code) || (code == KeyAction::CODE_NONE);
}

bool ShortLongSetting::isValue(const uint8_t code)
{
    return KeyAction::isKeypressCode(code) && !isBit(code) && (code != KeyAction::CODE_TOGGLE);
}

bool ShortLongSetting::isGroupOrNone(const uint8_t code)
{
    return (code == KeyAction::CODE_GROUP_FIRST) || (code == KeyAction::CODE_GROUP_SECOND) ||
           (code == KeyAction::CODE_NONE);
}
