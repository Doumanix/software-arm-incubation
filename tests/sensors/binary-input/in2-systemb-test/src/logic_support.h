/*
 *  logic_support.h - Helpers of the tests of the logics: image, start, contacts, external objects and the output.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_TEST_LOGIC_SUPPORT_H_
#define IN2_TEST_LOGIC_SUPPORT_H_

#include "in2_device.h"

#include <cstdint>
#include <vector>

/// The debounce time of the images of the logic tests, short to keep the simulated time short
constexpr unsigned LOGIC_DEBOUNCE_MS = 5;

/// The parameters of the tests of the logics: no start-up delay, short debounce time, all logics off
ParameterImage logicImage();

/// The objects of the logics @p logics (from 0), all with a 1 bit output
std::vector<GroupObjectSetup> logicObjectsOf(const std::vector<uint8_t>& logics);

/// Loads @p image and @p objects, starts the device and drops the telegrams of the start
void startLogicDevice(In2Device& device, const ParameterImage& image, const std::vector<GroupObjectSetup>& objects);

/// Sets the contact of @p channel and lets the debounce time of logicImage() pass
void moveLogicContact(In2Device& device, uint8_t channel, bool closed);

/// The object @p relativeObject of the logic @p logic receives a write telegram with @p value
void receiveLogicWrite(In2Device& device, uint8_t logic, uint16_t relativeObject, unsigned value);

/// The values of the write telegrams the output of @p logic has sent
std::vector<unsigned> outputWrites(const In2Device& device, uint8_t logic);

/// Reads the output of @p logic from the bus: the value of the response; the telegrams sent so far are dropped
unsigned readOutput(In2Device& device, uint8_t logic);

#endif /* IN2_TEST_LOGIC_SUPPORT_H_ */
