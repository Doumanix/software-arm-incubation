/*
 *  press_trigger.cpp - The contact change that presses the key of an input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "press_trigger.h"

namespace
{
    constexpr uint32_t TRIGGER_OFFSET = 38; //!< the contact change that presses the key

    constexpr uint8_t TRIGGER_OPENING = 0;
    constexpr uint8_t TRIGGER_CLOSING = 1;
} // namespace

bool PressTrigger::configure(const ApplicationParameters& parameters, const uint8_t channel)
{
    pressEdge = Edge::None;
    releaseEdge = Edge::None;
    const uint8_t trigger = parameters.channelOctet(channel, TRIGGER_OFFSET);
    if (trigger == TRIGGER_CLOSING)
    {
        pressEdge = Edge::Closing;
        releaseEdge = Edge::Opening;
    }
    if (trigger == TRIGGER_OPENING)
    {
        pressEdge = Edge::Opening;
        releaseEdge = Edge::Closing;
    }
    return pressEdge != Edge::None;
}

bool PressTrigger::pressing(const Edge input) const
{
    return (input != Edge::None) && (input == pressEdge);
}

bool PressTrigger::releasing(const Edge input) const
{
    return (input != Edge::None) && (input == releaseEdge);
}
