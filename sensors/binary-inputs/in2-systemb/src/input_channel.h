/*
 *  input_channel.h - A debounced input with a contact to GND.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_INPUT_CHANNEL_H_
#define IN2_SYSTEMB_INPUT_CHANNEL_H_

#include <sblib/timeout.h>

#include <cstdint>

/// A change of the debounced state of an input
enum class Edge : uint8_t
{
    None,
    Closing, //!< the contact closes, the pin goes low
    Opening  //!< the contact opens, the pin goes high
};

/**
 * @brief An input pin with pull-up, the contact connects it to GND.
 * @details A change of the pin counts when it lasts as long as the debounce time. The state at begin() is the first
 *          state, it is not an edge.
 */
class InputChannel
{
public:
    /**
     * @brief Configures the pin and reads its state.
     * @param inputPin    the pin of the input
     * @param debounceMs  time a change must last, at least 1 ms
     */
    void begin(int inputPin, uint32_t debounceMs);

    /**
     * @brief Looks at the pin, call it in every loop.
     * @return the edge of the debounced state since the last call
     */
    [[nodiscard]] Edge poll();

    /// true if the debounced state is closed
    [[nodiscard]] bool closed() const { return stableClosed; }

private:
    [[nodiscard]] bool pinClosed() const;

    int pin = 0;
    uint32_t debounceTimeMs = 1;
    bool stableClosed = false;
    Timeout debounce;
};

#endif /* IN2_SYSTEMB_INPUT_CHANNEL_H_ */
