/*
 *  config.h - Identity, number of inputs and input pins of in2-systemb.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_CONFIG_H_
#define IN2_SYSTEMB_CONFIG_H_

#include "sblib/io_pin_names.h"

#include <array>
#include <cstdint>
#include <iterator>

/// Identity of the application the ETS product loads: manufacturer, application number and version
constexpr int MANUFACTURER_ID = 0x0083;
constexpr int APPLICATION_NUMBER = 0x0476;
constexpr int APPLICATION_VERSION = 0x10;

/// Number of inputs of the image: 2, 4 or 6. The build must set IN2_SYSTEMB_INPUTS.
#if !defined(IN2_SYSTEMB_INPUTS)
#   error "in2-systemb: the build must set IN2_SYSTEMB_INPUTS to 2, 4 or 6"
#endif

/// Input pins of the first, second, ... input of the board; an image with fewer inputs uses the first ones. Pico 2
/// test board (RP2350): pull-up, the contact connects the pin to GND. The pins are free for applications in the board
/// file.
#if defined(SBLIB_BOARD_RP2350_PICO2_TESTBOARD)
constexpr int BOARD_INPUT_PINS[] = {GPIO2, GPIO3, GPIO6, GPIO7, GPIO10, GPIO11};
#elif defined(__LPC11XX__)
// Pins of the host emulation of the tests
constexpr int BOARD_INPUT_PINS[] = {PIO2_3, PIO2_2, PIO2_4, PIO2_5, PIO2_7, PIO2_8};
#else
#   error "in2-systemb: no input pins for this board"
#endif

/// What the variants differ in: the number of inputs, the device type of the parameters and the last octet of the
/// hardware type
#if IN2_SYSTEMB_INPUTS == 2
constexpr uint8_t CHANNEL_COUNT = 2;
constexpr uint8_t DEVICE_TYPE_VALUE = 1;
constexpr uint8_t HARDWARE_TYPE_LAST_OCTET = 0x4D;
#elif IN2_SYSTEMB_INPUTS == 4
constexpr uint8_t CHANNEL_COUNT = 4;
constexpr uint8_t DEVICE_TYPE_VALUE = 2;
constexpr uint8_t HARDWARE_TYPE_LAST_OCTET = 0x4E;
#elif IN2_SYSTEMB_INPUTS == 6
constexpr uint8_t CHANNEL_COUNT = 6;
constexpr uint8_t DEVICE_TYPE_VALUE = 3;
constexpr uint8_t HARDWARE_TYPE_LAST_OCTET = 0x4F;
#else
#   error "in2-systemb: IN2_SYSTEMB_INPUTS must be 2, 4 or 6"
#endif

static_assert(std::size(BOARD_INPUT_PINS) >= CHANNEL_COUNT, "an input pin for every input");

/// The input pins of this image: the first pins of the board
constexpr std::array<int, CHANNEL_COUNT> inputPins()
{
    std::array<int, CHANNEL_COUNT> pins{};
    for (uint8_t channel = 0; channel < CHANNEL_COUNT; channel++)
    {
        pins[channel] = BOARD_INPUT_PINS[channel];
    }
    return pins;
}

constexpr std::array<int, CHANNEL_COUNT> INPUT_PINS = inputPins();

/// Hardware type (PID_HARDWARE_TYPE) of the device, the ETS product checks it before the download
constexpr uint8_t HARDWARE_TYPE_SIZE = 6;
constexpr uint8_t HARDWARE_TYPE[HARDWARE_TYPE_SIZE] = {0x00, 0x83, 0x00, 0x00, 0x04, HARDWARE_TYPE_LAST_OCTET};

#endif /* IN2_SYSTEMB_CONFIG_H_ */
