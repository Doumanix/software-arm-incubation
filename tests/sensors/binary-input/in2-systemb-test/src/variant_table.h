/*
 *  variant_table.h - What the tests expect of the variant, from their own table and not from the application.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_TEST_VARIANT_TABLE_H_
#define IN2_TEST_VARIANT_TABLE_H_

#include "config.h"

#include <cstdint>

// The values of the variants are those of the ETS product database (application 0476h, version 10h): the parameter
// DeviceType (type PT-DeviceType, offset 2006) and the comparison before the download (LdCtrlCompareProp of the object
// 0, property 78 = PID_HARDWARE_TYPE, the last octet of its value). The build sets IN2_SYSTEMB_INPUTS.
#if IN2_SYSTEMB_INPUTS == 2
constexpr uint8_t VARIANT_INPUTS = 2;
constexpr uint8_t VARIANT_DEVICE_TYPE = 1;
constexpr uint8_t VARIANT_HARDWARE_TYPE_LAST_OCTET = 0x4D;
#elif IN2_SYSTEMB_INPUTS == 4
constexpr uint8_t VARIANT_INPUTS = 4;
constexpr uint8_t VARIANT_DEVICE_TYPE = 2;
constexpr uint8_t VARIANT_HARDWARE_TYPE_LAST_OCTET = 0x4E;
#elif IN2_SYSTEMB_INPUTS == 6
constexpr uint8_t VARIANT_INPUTS = 6;
constexpr uint8_t VARIANT_DEVICE_TYPE = 3;
constexpr uint8_t VARIANT_HARDWARE_TYPE_LAST_OCTET = 0x4F;
#else
#   error "in2-systemb tests: IN2_SYSTEMB_INPUTS must be 2, 4 or 6"
#endif

static_assert(CHANNEL_COUNT == VARIANT_INPUTS, "the application has the number of inputs of the variant");

#endif /* IN2_TEST_VARIANT_TABLE_H_ */
