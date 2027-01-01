/*
 *  level_step.h - A value of 1 octet that moves by a step between a lower and an upper limit.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_LEVEL_STEP_H_
#define IN2_SYSTEMB_LEVEL_STEP_H_

#include <cstdint>

/**
 * @brief The value after a step up or down, held between the limits.
 * @details The value is calculated wider than the octet: it never wraps around. A value outside of the limits comes
 *          back between them with the step.
 * @param level  the value before the step
 * @param step   the step
 * @param up     true moves the value up, false down
 * @param lower  the lower limit, not above @p upper
 * @param upper  the upper limit
 */
[[nodiscard]] inline uint8_t steppedLevel(const uint8_t level, const uint8_t step, const bool up, const uint8_t lower,
                                          const uint8_t upper)
{
    int next = level;
    if (up)
    {
        next += step;
    }
    else
    {
        next -= step;
    }
    if (next > upper)
    {
        next = upper;
    }
    if (next < lower)
    {
        next = lower;
    }
    return static_cast<uint8_t>(next);
}

#endif /* IN2_SYSTEMB_LEVEL_STEP_H_ */
