/*
 *  value_field.cpp - A value of the parameters that goes on the bus as it is: type and octets of the field.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "value_field.h"

namespace
{
    constexpr uint32_t OCTET_BITS = 8;

    /// The size and the used bits of a value type
    struct ValueType
    {
        uint8_t type;
        uint8_t octets;
        ComType objectType; //!< the type of the group object the value is written to
        uint32_t valueMsk;  //!< the bits of the field that belong to the type
    };

    constexpr uint8_t TYPE_BIT_1 = 14;
    constexpr uint8_t TYPE_BIT_2 = 15;
    constexpr uint8_t TYPE_OCTET_1 = 16;
    constexpr uint8_t TYPE_OCTETS_2_FLOAT = 18;
    constexpr uint8_t TYPE_OCTETS_2_UNSIGNED = 19;
    constexpr uint8_t TYPE_OCTETS_3 = 20;

    constexpr uint8_t ONE_OCTET = 1; //!< the number of octets of the types
    constexpr uint8_t TWO_OCTETS = 2;
    constexpr uint8_t THREE_OCTETS = 3;

    constexpr uint32_t ONE_BIT_Msk = 0x01;
    constexpr uint32_t TWO_BITS_Msk = 0x03;
    constexpr uint32_t ONE_OCTET_Msk = 0xFF;
    constexpr uint32_t TWO_OCTETS_Msk = 0xFFFF;
    constexpr uint32_t THREE_OCTETS_Msk = 0xFFFFFF;

    constexpr ValueType VALUE_TYPES[] = {
            {TYPE_BIT_1, ONE_OCTET, BIT_1, ONE_BIT_Msk},
            {TYPE_BIT_2, ONE_OCTET, BIT_2, TWO_BITS_Msk},
            {TYPE_OCTET_1, ONE_OCTET, BYTE_1, ONE_OCTET_Msk},
            {TYPE_OCTETS_2_FLOAT, TWO_OCTETS, BYTE_2, TWO_OCTETS_Msk},
            {TYPE_OCTETS_2_UNSIGNED, TWO_OCTETS, BYTE_2, TWO_OCTETS_Msk},
            {TYPE_OCTETS_3, THREE_OCTETS, BYTE_3, THREE_OCTETS_Msk},
    };

    /// The entry of @p type, nullptr if there is none
    const ValueType* findType(const uint8_t type)
    {
        for (const ValueType& valueType: VALUE_TYPES)
        {
            if (valueType.type == type)
            {
                return &valueType;
            }
        }
        return nullptr;
    }
} // namespace

void ValueField::configure(const ApplicationParameters& parameters, const uint8_t channel, const uint32_t typeOffset,
                           const uint32_t valueOffset)
{
    clear();
    const ValueType* valueType = findType(parameters.channelOctet(channel, typeOffset));
    if (valueType == nullptr)
    {
        return;
    }

    for (uint8_t index = 0; index < valueType->octets; index++)
    {
        value = (value << OCTET_BITS) | parameters.channelOctet(channel, valueOffset + index);
    }
    value &= valueType->valueMsk;
    octets = valueType->octets;
    objectType = valueType->objectType;
}

void ValueField::clear()
{
    octets = 0;
    objectType = BIT_1;
    value = 0;
}

bool ValueField::isValueType(const uint8_t type)
{
    return findType(type) != nullptr;
}

void ValueField::send(ComObjects& comObjects, const int object) const
{
    if (!valid() || (comObjects.objectType(object) != objectType))
    {
        return;
    }
    // The object keeps its value with the last octet of the telegram first: objectWrite() takes it as a number
    comObjects.objectWrite(object, value);
}
