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
