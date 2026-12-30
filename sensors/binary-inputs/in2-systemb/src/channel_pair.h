/*
 *  channel_pair.h - The other channel of two inputs that work as a pair.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_CHANNEL_PAIR_H_
#define IN2_SYSTEMB_CHANNEL_PAIR_H_

#include "parameters.h"

#include <cstdint>

/// The place of a channel in a complete pair
enum class PairRole : uint8_t
{
    None,  //!< not the input of a complete pair
    First, //!< the first input: an even channel
    Second //!< the second input: the next channel
};

/**
 * @brief What a channel knows about the other channel of the pair it could belong to.
 * @details The two channels of a pair are the channels 2n and 2n + 1. A pair is complete when the other channel has the
 *          same function and the matching setting; each function decides what matches.
 */
class ChannelPair
{
public:
    /// Value of partnerSetting() if the other channel has another function
    static constexpr uint16_t NO_SETTING = 0x100;

    /// true if @p channel is the first (even) channel of its pair
    [[nodiscard]] static bool isFirst(uint8_t channel);

    /**
     * @brief The setting of the other channel of the pair @p channel could belong to.
     * @param parameters  the loaded parameters
     * @param channel     the channel, from 0
     * @param mainType    the function the other channel must have
     * @return the octet of the setting, NO_SETTING if the other channel has another function
     */
    [[nodiscard]] static uint16_t partnerSetting(const ApplicationParameters& parameters, uint8_t channel,
                                                 uint8_t mainType);

    /**
     * @brief The place of @p channel in a pair: the first input is an even channel with the setting @p firstSetting
     *        and the next channel has the setting @p secondSetting.
     * @param parameters     the loaded parameters
     * @param channel        the channel, from 0
     * @param mainType       the function both channels must have
     * @param firstSetting   the setting of the first input
     * @param secondSetting  the setting of the second input
     * @return the role, PairRole::None if the pair is not complete or @p channel has another function
     */
    [[nodiscard]] static PairRole roleOf(const ApplicationParameters& parameters, uint8_t channel, uint8_t mainType,
                                         uint8_t firstSetting, uint8_t secondSetting);
};

#endif /* IN2_SYSTEMB_CHANNEL_PAIR_H_ */
