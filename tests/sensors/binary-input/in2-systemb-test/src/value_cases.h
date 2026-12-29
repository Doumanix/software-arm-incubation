/*
 *  value_cases.h - The values of the function "Values" the tests send: one for every type, and what mutes it.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_TEST_VALUE_CASES_H_
#define IN2_TEST_VALUE_CASES_H_

#include "parameter_image.h"

#include <cstdint>
#include <vector>

/// Values of one octet, as the ETS writes them
constexpr uint8_t SOME_OCTET = 0xA5;
constexpr uint8_t OTHER_OCTET = 0x3C;

/// A value of the function "Values", another value of the same type and the size of the group object they go to
struct ValueCase
{
    ValueSetup setup;
    ValueSetup other;   //!< differs from setup in every octet
    uint8_t objectType; //!< BIT_* and BYTE_* of the sblib
};

/// Every type of the function; the type "2 bit" with all its four values, unequal octets for the others
std::vector<ValueCase> valueCases();

/// A value and a group object of another size than its type
struct SizeMismatch
{
    ValueSetup setup;
    uint8_t objectType;
};

/// A type on objects of another size, and 1 bit, 2 bit and 1 octet on each other (their size is the same)
std::vector<SizeMismatch> sizeMismatches();

/// An octet of the parameters of a channel and a value that mutes the function "Values"
struct ValueSilence
{
    uint32_t offset;
    uint8_t value;
};

/// Other functions, settings the function does not know and the settings of "Push button short and long"
std::vector<ValueSilence> valueSilences();

#endif /* IN2_TEST_VALUE_CASES_H_ */
