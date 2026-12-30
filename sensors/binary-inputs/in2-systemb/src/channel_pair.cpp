/*
 *  channel_pair.cpp - The other channel of two inputs that work as a pair.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "channel_pair.h"

bool ChannelPair::isFirst(const uint8_t channel)
{
    return channel == pairFirst(channel);
}

uint16_t ChannelPair::partnerSetting(const ApplicationParameters& parameters, const uint8_t channel,
                                     const uint8_t mainType)
{
    const uint8_t partner = pairPartner(channel);
    if (parameters.channelOctet(partner, CHANNEL_MAIN_TYPE_OFFSET) != mainType)
    {
        return NO_SETTING;
    }
    return parameters.channelOctet(partner, CHANNEL_SUB_TYPE_OFFSET);
}

PairRole ChannelPair::roleOf(const ApplicationParameters& parameters, const uint8_t channel, const uint8_t mainType,
                             const uint8_t firstSetting, const uint8_t secondSetting)
{
    if (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != mainType)
    {
        return PairRole::None;
    }

    // A pair needs the first input in an even channel and the second input in the next one
    const uint8_t setting = parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET);
    const uint16_t partner = partnerSetting(parameters, channel, mainType);
    const bool firstChannel = isFirst(channel);
    if ((setting == firstSetting) && firstChannel && (partner == secondSetting))
    {
        return PairRole::First;
    }
    if ((setting == secondSetting) && !firstChannel && (partner == firstSetting))
    {
        return PairRole::Second;
    }
    return PairRole::None;
}
