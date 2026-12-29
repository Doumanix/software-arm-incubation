/*
 *  value_cases.cpp - The values of the function "Values" the tests send: one for every type, and what mutes it.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "value_cases.h"

#include <sblib/eib/types.h>

namespace
{
    constexpr uint8_t FLOAT_HIGH = 0x0C; //!< the octets of 2 octet values differ, the high octet goes first
    constexpr uint8_t FLOAT_LOW = 0x1A;
    constexpr uint8_t UNSIGNED_HIGH = 0xAB;
    constexpr uint8_t UNSIGNED_LOW = 0xCD;
    constexpr uint8_t RGB_RED = 0x12;
    constexpr uint8_t RGB_GREEN = 0x34;
    constexpr uint8_t RGB_BLUE = 0x56;

    // Settings of the octets that name the function and its setting, from the parameter list of the ETS product
    constexpr uint8_t MAIN_TYPE_DIMMING = 1;
    constexpr uint8_t MAIN_TYPE_BLINDS = 2;
    constexpr uint8_t MAIN_TYPE_SCENE = 3;
    constexpr uint8_t MAIN_TYPE_SHORT_LONG = 7; //!< "Push button short and long"
    constexpr uint8_t MAIN_TYPE_NOT_KNOWN = 255;
    constexpr uint8_t SUB_TYPE_SHORT_LONG_SINGLE_EDGE = 7;
    constexpr uint8_t SUB_TYPE_SHORT_LONG_BOTH_EDGES = 30;
    constexpr uint8_t SUB_TYPE_NOT_KNOWN = 27;
    constexpr uint8_t TRIGGER_BOTH_EDGES = 2; //!< "closing and opening" has a setting of its own
    constexpr uint8_t TYPE_NONE = 0;
    constexpr uint8_t TYPE_NOT_KNOWN = 255;
} // namespace

std::vector<ValueCase> valueCases()
{
    return {
            {{ValueType::ONE_BIT, {0}}, {ValueType::ONE_BIT, {1}}, BIT_1},
            {{ValueType::ONE_BIT, {1}}, {ValueType::ONE_BIT, {0}}, BIT_1},
            {{ValueType::TWO_BITS, {0}}, {ValueType::TWO_BITS, {3}}, BIT_2},
            {{ValueType::TWO_BITS, {1}}, {ValueType::TWO_BITS, {2}}, BIT_2},
            {{ValueType::TWO_BITS, {2}}, {ValueType::TWO_BITS, {1}}, BIT_2},
            {{ValueType::TWO_BITS, {3}}, {ValueType::TWO_BITS, {0}}, BIT_2},
            {{ValueType::ONE_OCTET, {SOME_OCTET}}, {ValueType::ONE_OCTET, {OTHER_OCTET}}, BYTE_1},
            {{ValueType::TWO_OCTETS_FLOAT, {FLOAT_HIGH, FLOAT_LOW}},
             {ValueType::TWO_OCTETS_FLOAT, {FLOAT_LOW, FLOAT_HIGH}},
             BYTE_2},
            {{ValueType::TWO_OCTETS_UNSIGNED, {UNSIGNED_HIGH, UNSIGNED_LOW}},
             {ValueType::TWO_OCTETS_UNSIGNED, {UNSIGNED_LOW, UNSIGNED_HIGH}},
             BYTE_2},
            {{ValueType::THREE_OCTETS, {RGB_RED, RGB_GREEN, RGB_BLUE}},
             {ValueType::THREE_OCTETS, {RGB_BLUE, RGB_RED, RGB_GREEN}},
             BYTE_3},
    };
}

std::vector<SizeMismatch> sizeMismatches()
{
    const ValueSetup oneOctet = {ValueType::ONE_OCTET, {SOME_OCTET}};
    const ValueSetup twoOctets = {ValueType::TWO_OCTETS_FLOAT, {FLOAT_HIGH, FLOAT_LOW}};
    const ValueSetup threeOctets = {ValueType::THREE_OCTETS, {RGB_RED, RGB_GREEN, RGB_BLUE}};
    return {
            {{ValueType::ONE_BIT, {1}}, BYTE_1},
            {{ValueType::ONE_BIT, {1}}, BIT_2},
            {{ValueType::TWO_BITS, {1}}, BIT_1},
            {oneOctet, BIT_1},
            {oneOctet, BIT_2},
            {{ValueType::ONE_BIT, {1}}, BYTE_2},
            {{ValueType::TWO_BITS, {1}}, BYTE_3},
            {oneOctet, BYTE_2},
            {oneOctet, BYTE_3},
            {twoOctets, BYTE_1},
            {twoOctets, BYTE_3},
            {{ValueType::TWO_OCTETS_UNSIGNED, {UNSIGNED_HIGH, UNSIGNED_LOW}}, BYTE_4},
            {threeOctets, BYTE_1},
            {threeOctets, BYTE_2},
            {threeOctets, BYTE_4},
    };
}

std::vector<ValueSilence> valueSilences()
{
    return {
            {ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING},
            {ChannelOffset::MAIN_TYPE, MAIN_TYPE_BLINDS},
            {ChannelOffset::MAIN_TYPE, MAIN_TYPE_SCENE},
            {ChannelOffset::MAIN_TYPE, MAIN_TYPE_SHORT_LONG},
            {ChannelOffset::MAIN_TYPE, MAIN_TYPE_NOT_KNOWN},
            {ChannelOffset::SUB_TYPE, SUB_TYPE_SHORT_LONG_SINGLE_EDGE},
            {ChannelOffset::SUB_TYPE, SUB_TYPE_SHORT_LONG_BOTH_EDGES},
            {ChannelOffset::SUB_TYPE, SUB_TYPE_NOT_KNOWN},
            {ChannelOffset::TRIGGER, TRIGGER_BOTH_EDGES},
            {ChannelOffset::VALUE_TYPE, TYPE_NONE},
            {ChannelOffset::VALUE_TYPE, TYPE_NOT_KNOWN},
    };
}
