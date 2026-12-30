/*
 *  key_stages.h - The stages of a key that is held: the long and the extra long keypress of an input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_KEY_STAGES_H_
#define IN2_SYSTEMB_KEY_STAGES_H_

#include "long_keypress.h"
#include "parameters.h"

#include <cstdint>

/**
 * @brief The key of an input and the times after which its keypress is long and extra long.
 * @details Both times count from the debounced pressing of the contact. Each stage is reported once per keypress, when
 *          its time has passed. The time for the extra long keypress is optional: 0 means there is none. If both
 *          times have passed in the same pass of the main loop, the long keypress is reported first. If the time of
 *          the extra long keypress is not above the one of the long keypress, each stage is reported at its own time.
 */
class KeyStages
{
public:
    /// The stage whose time has passed
    enum class Stage : uint8_t
    {
        None,
        Long,
        ExtraLong
    };

    /// Octet of the channels with the time for the extra long keypress, 16 bit, 0: there is none
    static constexpr uint32_t EXTRA_LONG_KEYPRESS_OFFSET = 36;

    /**
     * @brief Reads the times of @p channel and forgets a key that is held.
     * @param parameters     the loaded parameters
     * @param channel        the channel, from 0
     * @param withExtraLong  false if the function has no extra long keypress, whatever the octets hold
     */
    void configure(const ApplicationParameters& parameters, uint8_t channel, bool withExtraLong);

    /// The key counts from now on and the times begin
    void press();

    /// The key is released, or it does not count any more
    void release();

    /// true if the key is held and counts
    [[nodiscard]] bool held() const { return longTime.held(); }

    /// The next stage whose time has passed, Stage::None if there is none; call it until it returns Stage::None
    [[nodiscard]] Stage next();

private:
    LongKeypress longTime;
    LongKeypress extraLongTime;
    bool hasExtraLong = false;
};

#endif /* IN2_SYSTEMB_KEY_STAGES_H_ */
