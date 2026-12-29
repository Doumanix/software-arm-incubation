/*
 *  toggle_value_list.cpp - The values an input toggles between, and the one it sent last.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "toggle_value_list.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t COUNT_OFFSET = 2;       //!< the number of values, minus 1
    constexpr uint32_t FIRST_VALUE_OFFSET = 4; //!< the first value, the next ones follow
    constexpr uint32_t VALUE_STRIDE = 4;       //!< distance of the fields of the values
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;
    constexpr uint32_t SWITCH_MODE_OFFSET = 45; //!< bit field, see OVERRUN_Pos

    constexpr uint8_t OVERRUN_Pos = 0; //!< 1: the first value follows the last one

    constexpr uint8_t MIN_COUNT_OCTET = 1; //!< 2 values
    constexpr uint8_t MAX_COUNT_OCTET = 3; //!< 4 values
    constexpr uint8_t COUNT_OFFSET_FROM_OCTET = 1;

    // The octet at OBJECT_TYPE_OFFSET
    constexpr uint8_t OBJECT_TYPE_TWO_BITS = 1;
    constexpr uint8_t OBJECT_TYPE_ONE_OCTET = 2;
    constexpr uint8_t OBJECT_TYPE_FLOAT = 4;
    constexpr uint8_t OBJECT_TYPE_UNSIGNED = 5;
    constexpr uint8_t OBJECT_TYPE_THREE_OCTETS = 6;
    constexpr uint8_t OBJECT_TYPE_SCENE = 10;

    constexpr uint8_t SAVE_SCENE_Msk = 0x80;
    constexpr uint32_t ZERO = 0;

    /// The octet that names the value type of an object type of the list, 0 if the list does not know it
    uint8_t valueTypeOf(const uint8_t objectType)
    {
        switch (objectType)
        {
            case OBJECT_TYPE_TWO_BITS:
                return ValueField::TYPE_BIT_2;
            case OBJECT_TYPE_ONE_OCTET:
            case OBJECT_TYPE_SCENE:
                return ValueField::TYPE_OCTET_1;
            case OBJECT_TYPE_FLOAT:
                return ValueField::TYPE_OCTETS_2_FLOAT;
            case OBJECT_TYPE_UNSIGNED:
                return ValueField::TYPE_OCTETS_2_UNSIGNED;
            case OBJECT_TYPE_THREE_OCTETS:
                return ValueField::TYPE_OCTETS_3;
            default:
                return 0;
        }
    }
} // namespace

bool ToggleValueList::configure(const ApplicationParameters& parameters, const uint8_t channel)
{
    count = 0;
    scene = false;
    statusObject = false;
    forgetPlace();
    zeroValue.clear();
    const uint8_t countOctet = parameters.channelOctet(channel, COUNT_OFFSET);
    const uint8_t objectType = parameters.channelOctet(channel, OBJECT_TYPE_OFFSET);
    const uint8_t valueType = valueTypeOf(objectType);
    if ((countOctet < MIN_COUNT_OCTET) || (countOctet > MAX_COUNT_OCTET) || (valueType == 0))
    {
        return false;
    }

    count = static_cast<uint8_t>(countOctet + COUNT_OFFSET_FROM_OCTET);
    for (uint8_t index = 0; index < count; index++)
    {
        values[index].configureType(valueType, parameters, channel, FIRST_VALUE_OFFSET + index * VALUE_STRIDE);
    }
    zeroValue.configureConstant(valueType, ZERO);
    overrun = ApplicationParameters::bitSet(parameters.channelOctet(channel, SWITCH_MODE_OFFSET), OVERRUN_Pos);
    scene = (objectType == OBJECT_TYPE_SCENE);
    statusObject = (objectType == OBJECT_TYPE_ONE_OCTET) || (objectType == OBJECT_TYPE_FLOAT) ||
                   (objectType == OBJECT_TYPE_UNSIGNED);
    return true;
}

void ToggleValueList::clear()
{
    count = 0;
    scene = false;
    statusObject = false;
    zeroValue.clear();
    forgetPlace();
}

void ToggleValueList::forgetPlace()
{
    place = UNKNOWN_PLACE;
}

const ValueField& ToggleValueList::step(const bool forward)
{
    const uint8_t last = lastIndex();
    uint8_t target = 0;
    if (place == UNKNOWN_PLACE)
    {
        target = 0;
        if (!forward)
        {
            target = last;
        }
    }
    else if (forward)
    {
        target = place;
        if (place < last)
        {
            target = static_cast<uint8_t>(place + 1);
        }
        else if (overrun)
        {
            target = 0;
        }
    }
    else
    {
        target = place;
        if (place > 0)
        {
            target = static_cast<uint8_t>(place - 1);
        }
        else if (overrun)
        {
            target = last;
        }
    }
    return select(target);
}

const ValueField& ToggleValueList::select(const uint8_t index)
{
    place = index;
    return values[index];
}

ValueField ToggleValueList::sceneToSave() const
{
    ValueField saved;
    if (scene && (place != UNKNOWN_PLACE))
    {
        saved = values[place].withBits(SAVE_SCENE_Msk);
    }
    return saved;
}

void ToggleValueList::followStatus(ComObjects& comObjects, const int object)
{
    forgetPlace();
    for (uint8_t index = 0; index < count; index++)
    {
        if (values[index].matches(comObjects, object))
        {
            place = index;
            return;
        }
    }
}
