/*
 *  parameter_image.h - The parameter segment of the ETS product as the tests build it.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_TEST_PARAMETER_IMAGE_H_
#define IN2_TEST_PARAMETER_IMAGE_H_

#include <cstdint>
#include <vector>

/// Offsets of the parameter segment, from the parameter list of the ETS product
namespace ParameterOffset
{
    constexpr uint32_t SEGMENT_SIZE = 2008;
    constexpr uint32_t STARTUP_DELAY = 0;    //!< 16 bit, seconds
    constexpr uint32_t DEBOUNCE_TIME = 2;    //!< 8 bit, milliseconds
    constexpr uint32_t OPERATION_CYCLE = 8;  //!< 16 bit, minutes, 0: not cyclic
    constexpr uint32_t START_OPTIONS = 2004; //!< bit 6 (value 02h): request the status for toggling
    constexpr uint32_t DEVICE_TYPE = 2006;   //!< 1: two input device
    constexpr uint32_t CHANNELS = 12;        //!< first channel
    constexpr uint32_t CHANNEL_SIZE = 48;
} // namespace ParameterOffset

/// Values of the product defaults
constexpr uint16_t DEFAULT_STARTUP_DELAY_S = 2;
constexpr uint8_t DEFAULT_DEBOUNCE_TIME_MS = 30;
constexpr uint8_t DEVICE_TYPE_TWO_INPUTS = 1;
constexpr uint8_t DEVICE_TYPE_OTHER = 2; //!< another device of the product, not this one

/**
 * @brief The octets of the parameter segment, all 0 except the defaults of the general parameters.
 */
class ParameterImage
{
public:
    ParameterImage();

    void setOctet(uint32_t offset, uint8_t value);
    void setWord(uint32_t offset, uint16_t value);
    void setChannelOctet(uint8_t channel, uint32_t offset, uint8_t value);
    void setChannelWord(uint8_t channel, uint32_t offset, uint16_t value);

    /// Cuts the segment to @p size octets, as a download of an older or another product would leave it
    void truncate(uint32_t size);

    [[nodiscard]] const std::vector<uint8_t>& octets() const { return content; }

private:
    std::vector<uint8_t> content;
};

#endif /* IN2_TEST_PARAMETER_IMAGE_H_ */
