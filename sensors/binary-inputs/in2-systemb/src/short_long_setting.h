/*
 *  short_long_setting.h - Which function owns an input that is set to "Switch/Send values short/long".
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_SHORT_LONG_SETTING_H_
#define IN2_SYSTEMB_SHORT_LONG_SETTING_H_

#include "parameters.h"

#include <cstdint>

/**
 * @brief Decides from the octets of the parameters whether an input belongs to ShortLongFunction.
 * @details "Switch" and "Send values" use the same settings (29 for one input, 25 and 26 for a pair) as "Switch/Send
 *          values short/long" with "send the short keypress", and the octets of their actions overlap. The octets
 *          decide, not the function that was selected in the ETS: the input belongs to ShortLongFunction if one of the
 *          actions is a code that only that function knows. Then no other function sends for the input. The settings
 *          7 (one input) and 23 and 24 (a pair) belong to ShortLongFunction in any case, and an input with the time
 *          octets of the additional object belongs to the other functions.
 */
class ShortLongSetting
{
public:
    /// Setting of one input that sends the short keypress when the key is released
    static constexpr uint8_t SUB_TYPE_RELEASED = 7;
    /// Setting of one input that sends the short keypress at once
    static constexpr uint8_t SUB_TYPE_PRESSED = 29;
    /// Settings of a pair that sends the short keypress when the key is released (first and second input)
    static constexpr uint8_t SUB_TYPE_PAIR_RELEASED_FIRST = 23;
    static constexpr uint8_t SUB_TYPE_PAIR_RELEASED_SECOND = 24;
    /// Settings of a pair that sends the short keypress at once
    static constexpr uint8_t SUB_TYPE_PAIR_PRESSED_FIRST = 25;
    static constexpr uint8_t SUB_TYPE_PAIR_PRESSED_SECOND = 26;

    /// true if the one input @p channel with the setting @p subType belongs to ShortLongFunction
    [[nodiscard]] static bool ownsSingle(const ApplicationParameters& parameters, uint8_t channel, uint8_t subType);

    /**
     * @brief true if the pair with the first channel @p firstChannel and the settings 25 and 26 belongs to
     *        ShortLongFunction.
     * @details The pair is "Switch" with the codes 0 and 1 for the short keypress and 0, 1 and 255 for the long
     *          keypress, or "Send values" with a type of a value for the short keypress and 4, 5 and 255 for the long
     *          keypress, or any other combination of the codes this function knows. The time octets of the additional
     *          object (8000h and 8001h) are for the other functions.
     */
    [[nodiscard]] static bool ownsPressedPair(const ApplicationParameters& parameters, uint8_t firstChannel);

private:
    [[nodiscard]] static bool isOwnCode(uint8_t code);
    [[nodiscard]] static bool isBit(uint8_t code);
    [[nodiscard]] static bool isBitOrNone(uint8_t code);
    [[nodiscard]] static bool isValue(uint8_t code);
    [[nodiscard]] static bool isGroupOrNone(uint8_t code);
};

#endif /* IN2_SYSTEMB_SHORT_LONG_SETTING_H_ */
