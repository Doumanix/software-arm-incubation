/*
 *  config.h - Identity and input pins of in2-systemb.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_CONFIG_H_
#define IN2_SYSTEMB_CONFIG_H_

#include "sblib/io_pin_names.h"

#include <cstdint>

/// Identity of the application the ETS product loads: manufacturer, application number and version
constexpr int MANUFACTURER_ID = 0x0083;
constexpr int APPLICATION_NUMBER = 0x0476;
constexpr int APPLICATION_VERSION = 0x10;

/// Hardware type (PID_HARDWARE_TYPE) of the two input device, the ETS product checks it before the download
constexpr uint8_t HARDWARE_TYPE_SIZE = 6;
constexpr uint8_t HARDWARE_TYPE[HARDWARE_TYPE_SIZE] = {0x00, 0x83, 0x00, 0x00, 0x04, 0x4D};

/// Number of inputs of the device
constexpr uint8_t CHANNEL_COUNT = 2;

#if defined(SBLIB_BOARD_RP2350_PICO2_TESTBOARD)
// Pico 2 test board (RP2350): both inputs with pull-up, the contact connects the pin to GND
constexpr int INPUT_PINS[CHANNEL_COUNT] = {GPIO2, GPIO3};
#elif defined(__LPC11XX__)
// Pins of the host emulation of the tests
constexpr int INPUT_PINS[CHANNEL_COUNT] = {PIO2_3, PIO2_2};
#else
#   error "in2-systemb: no input pins for this board"
#endif

#endif /* IN2_SYSTEMB_CONFIG_H_ */
