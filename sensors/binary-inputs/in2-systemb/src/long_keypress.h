/*
 *  long_keypress.h - A key that is held: the time for the long keypress of an input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_LONG_KEYPRESS_H_
#define IN2_SYSTEMB_LONG_KEYPRESS_H_

#include "parameters.h"

#include <sblib/timeout.h>

#include <cstdint>

/**
 * @brief The key of an input that counts, and the time after which its keypress is long.
 * @details The time of the parameters counts from the debounced closing of the contact. A keypress that ends before the
 *          time has passed is short. A function reads held() and expired() in every loop pass and decides what a
 *          short and a long keypress do.
 */
class LongKeypress
{
public:
    /// Octet of the channels with the time for the long keypress of most functions
    static constexpr uint32_t LONG_KEYPRESS_OFFSET = 30;

    /// Reads the time for the long keypress of @p channel from the parameters and forgets a key that is held
    void configure(const ApplicationParameters& parameters, uint8_t channel);

    /// As above, with the time at the octet @p timeOffset of the channel
    void configure(const ApplicationParameters& parameters, uint8_t channel, uint32_t timeOffset);

    /// The time at the octet @p timeOffset of @p channel in milliseconds, at least 1; 0 takes the basic setting
    [[nodiscard]] static uint32_t decodeTimeMs(const ApplicationParameters& parameters, uint8_t channel,
                                               uint32_t timeOffset);

    /// The key counts from now on and the time begins
    void press();

    /// The key is released, or it does not count any more
    void release();

    /// true if the key is held and counts
    [[nodiscard]] bool held() const { return pressed; }

    /// true once if the key is held and the time has passed
    [[nodiscard]] bool expired();

private:
    bool pressed = false;
    uint32_t timeMs = 0;
    Timeout timer;
};

#endif /* IN2_SYSTEMB_LONG_KEYPRESS_H_ */
