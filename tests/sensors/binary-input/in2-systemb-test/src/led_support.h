/*
 *  led_support.h - Helpers of the tests of the function "LED output": image, objects and the state of the pin.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_TEST_LED_SUPPORT_H_
#define IN2_TEST_LED_SUPPORT_H_

#include "in2_device.h"

#include <cstdint>
#include <vector>

/// Flags of the object of the function: the bus writes it, the channel never sends (W, C)
constexpr uint8_t FLAGS_WRITE_COMM = COMCONF_WRITE | COMCONF_COMM | COMCONF_PRIO_LOW;

/// The steps of a wait that checks the LED: shorter than its shortest pulse
constexpr unsigned LED_OBSERVE_STEP_MS = 10;

/// The object of the channel: it receives, with the value type @p type
std::vector<GroupObjectSetup> ledObjects(uint8_t channel, uint8_t type = BIT_1);

/// The parameters of a device whose channel @p channel is an LED output as @p setup, with the defaults of the product
ParameterImage ledImage(uint8_t channel, const LedSetup& setup);

/// Loads @p image and @p objects and starts the device: the first pass of the application has read the parameters, the
/// telegrams of the start stay observable
void startLedDevice(In2Device& device, const ParameterImage& image, const std::vector<GroupObjectSetup>& objects);

/// The object of @p channel receives a write telegram with @p value, the application handles it at once
void receiveLedValue(In2Device& device, uint8_t channel, unsigned value);

/// Lets @p durationMs pass in steps of LED_OBSERVE_STEP_MS and tells whether the LED was lit (@p lit) after every step
bool ledStays(In2Device& device, uint8_t channel, bool lit, unsigned durationMs);

/// true if the pin of @p channel is an output at the high level: the LED is driven
bool ledLit(const In2Device& device, uint8_t channel);

#endif /* IN2_TEST_LED_SUPPORT_H_ */
