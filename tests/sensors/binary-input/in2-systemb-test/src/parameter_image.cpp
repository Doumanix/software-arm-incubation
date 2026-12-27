/*
 *  parameter_image.cpp - The parameter segment of the ETS product as the tests build it.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "parameter_image.h"

#include <cstddef>

namespace
{
    constexpr unsigned int OCTET_BITS = 8;
    constexpr uint16_t LOW_OCTET_Msk = 0x00FF;
} // namespace

ParameterImage::ParameterImage() :
    content(ParameterOffset::SEGMENT_SIZE, 0)
{
    setWord(ParameterOffset::STARTUP_DELAY, DEFAULT_STARTUP_DELAY_S);
    setOctet(ParameterOffset::DEBOUNCE_TIME, DEFAULT_DEBOUNCE_TIME_MS);
    setOctet(ParameterOffset::DEVICE_TYPE, DEVICE_TYPE_TWO_INPUTS);
}

void ParameterImage::setOctet(const uint32_t offset, const uint8_t value)
{
    content.at(offset) = value;
}

void ParameterImage::setWord(const uint32_t offset, const uint16_t value)
{
    setOctet(offset, static_cast<uint8_t>(value >> OCTET_BITS));
    setOctet(offset + 1, static_cast<uint8_t>(value & LOW_OCTET_Msk));
}

void ParameterImage::truncate(const uint32_t size)
{
    content.resize(size);
}

void ParameterImage::setChannelOctet(const uint8_t channel, const uint32_t offset, const uint8_t value)
{
    setOctet(ParameterOffset::CHANNELS + channel * ParameterOffset::CHANNEL_SIZE + offset, value);
}

void ParameterImage::setChannelWord(const uint8_t channel, const uint32_t offset, const uint16_t value)
{
    setWord(ParameterOffset::CHANNELS + channel * ParameterOffset::CHANNEL_SIZE + offset, value);
}
