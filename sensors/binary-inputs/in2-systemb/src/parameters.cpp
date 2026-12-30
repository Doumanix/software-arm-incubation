/*
 *  parameters.cpp - The parameters the ETS loaded into the device (application program 1).
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "parameters.h"

#include "config.h"

namespace
{
    /// Index of the table of the application program 1 in the store of the user EEPROM (object 4, tables count from 0)
    constexpr uint32_t PARAMETER_TABLE_INDEX = OBJECT_IDX_APPLICATION_PROGRAM1 - 1;
} // namespace

ApplicationParameters::ApplicationParameters(SYSTEMB& bcuInstance) :
    bcu(bcuInstance)
{}

bool ApplicationParameters::refresh()
{
    segmentStart = 0;
    for (int objectIdx = OBJECT_IDX_ADDRESS_TABLE; objectIdx <= OBJECT_IDX_APPLICATION_PROGRAM1; objectIdx++)
    {
        if (bcu.userEeprom->loadState(objectIdx) != LS_LOADED)
        {
            return false;
        }
    }

    const SystemBStore& store = static_cast<UserEepromSYSTEMB*>(bcu.userEeprom)->store();
    if (store.allocationSize(PARAMETER_TABLE_INDEX) < PARAMETER_SEGMENT_SIZE)
    {
        return false;
    }

    const uint32_t start = store.tableAddr(PARAMETER_TABLE_INDEX);
    if (start == 0)
    {
        return false;
    }

    segmentStart = start;
    if (octet(DEVICE_TYPE_OFFSET) != DEVICE_TYPE_VALUE)
    {
        segmentStart = 0;
        return false;
    }
    return true;
}

uint8_t ApplicationParameters::octet(const uint32_t offset) const
{
    return bcu.userEeprom->getUInt8(segmentStart + offset);
}

uint16_t ApplicationParameters::word(const uint32_t offset) const
{
    return bcu.userEeprom->getUInt16(segmentStart + offset);
}

uint8_t ApplicationParameters::channelOctet(const uint8_t channel, const uint32_t offset) const
{
    return octet(CHANNEL_PARAMETERS_START + channel * CHANNEL_PARAMETERS_SIZE + offset);
}

uint16_t ApplicationParameters::channelWord(const uint8_t channel, const uint32_t offset) const
{
    return word(CHANNEL_PARAMETERS_START + channel * CHANNEL_PARAMETERS_SIZE + offset);
}

bool ApplicationParameters::bitSet(const uint8_t value, const uint8_t bitPos)
{
    return (value & (FIRST_BIT_Msk >> bitPos)) != 0;
}
