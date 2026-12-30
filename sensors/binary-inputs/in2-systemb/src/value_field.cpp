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

    constexpr uint8_t ONE_OCTET = 1; //!< the number of octets of the types
    constexpr uint8_t TWO_OCTETS = 2;
    constexpr uint8_t THREE_OCTETS = 3;

    constexpr uint32_t ONE_BIT_Msk = 0x01;
    constexpr uint32_t TWO_BITS_Msk = 0x03;
    constexpr uint32_t ONE_OCTET_Msk = 0xFF;
    constexpr uint32_t TWO_OCTETS_Msk = 0xFFFF;
    constexpr uint32_t THREE_OCTETS_Msk = 0xFFFFFF;

    constexpr ValueType VALUE_TYPES[] = {
            {ValueField::TYPE_BIT_1, ONE_OCTET, BIT_1, ONE_BIT_Msk},
            {ValueField::TYPE_BIT_2, ONE_OCTET, BIT_2, TWO_BITS_Msk},
            {ValueField::TYPE_OCTET_1, ONE_OCTET, BYTE_1, ONE_OCTET_Msk},
            {ValueField::TYPE_OCTETS_2_FLOAT, TWO_OCTETS, BYTE_2, TWO_OCTETS_Msk},
            {ValueField::TYPE_OCTETS_2_UNSIGNED, TWO_OCTETS, BYTE_2, TWO_OCTETS_Msk},
            {ValueField::TYPE_OCTETS_3, THREE_OCTETS, BYTE_3, THREE_OCTETS_Msk},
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
    configureType(parameters.channelOctet(channel, typeOffset), parameters, channel, valueOffset);
}

void ValueField::configureType(const uint8_t type, const ApplicationParameters& parameters, const uint8_t channel,
                               const uint32_t valueOffset)
{
    clear();
    const ValueType* valueType = findType(type);
    if (valueType == nullptr)
    {
        return;
    }

    for (uint8_t index = 0; index < valueType->octets; index++)
    {
        value = (value << OCTET_BITS) | parameters.channelOctet(channel, valueOffset + index);
    }
    valueMsk = valueType->valueMsk;
    value &= valueMsk;
    octets = valueType->octets;
    objectType = valueType->objectType;
}

void ValueField::clear()
{
    octets = 0;
    objectType = BIT_1;
    value = 0;
    valueMsk = 0;
}

void ValueField::configureConstant(const uint8_t type, const uint32_t newValue)
{
    clear();
    const ValueType* valueType = findType(type);
    if (valueType == nullptr)
    {
        return;
    }

    valueMsk = valueType->valueMsk;
    value = newValue & valueMsk;
    octets = valueType->octets;
    objectType = valueType->objectType;
}

ValueField ValueField::withBits(const uint32_t bits) const
{
    ValueField copy = *this;
    copy.value |= bits & valueMsk;
    return copy;
}

bool ValueField::matches(ComObjects& comObjects, const int object) const
{
    if (!valid() || (comObjects.objectType(object) != objectType))
    {
        return false;
    }
    return (comObjects.objectRead(object) & valueMsk) == value;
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
