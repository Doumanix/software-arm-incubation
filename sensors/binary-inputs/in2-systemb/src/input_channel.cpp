/*
 *  input_channel.cpp - A debounced input with a contact to GND.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "input_channel.h"

#include <sblib/digital_pin.h>

namespace
{
    constexpr uint32_t MIN_DEBOUNCE_TIME_MS = 1; //!< Timeout::start(0) would not start
} // namespace

void InputChannel::begin(const int inputPin, const uint32_t debounceMs)
{
    pin = inputPin;
    debounceTimeMs = debounceMs;
    if (debounceTimeMs < MIN_DEBOUNCE_TIME_MS)
    {
        debounceTimeMs = MIN_DEBOUNCE_TIME_MS;
    }
    pinMode(pin, INPUT | PULL_UP);
    stableClosed = pinClosed();
    debounce.stop();
}

Edge InputChannel::poll()
{
    if (pinClosed() == stableClosed)
    {
        debounce.stop(); // a change that does not last is bounce
        return Edge::None;
    }

    if (debounce.stopped())
    {
        debounce.start(debounceTimeMs);
        return Edge::None;
    }

    if (!debounce.expired())
    {
        return Edge::None;
    }

    stableClosed = !stableClosed;
    if (stableClosed)
    {
        return Edge::Closing;
    }
    return Edge::Opening;
}

bool InputChannel::pinClosed() const
{
    return !digitalRead(pin);
}
