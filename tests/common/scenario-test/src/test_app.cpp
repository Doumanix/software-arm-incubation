/*
 *  test_app.cpp - Minimal BCU1 application for the host test of ScenarioDevice
 *
 *  Copyright (c) 2026 Doumanix <doumanix@gmx.de>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "test_app.h"
#include "scenario_device.h"

BCU1 bcu;

BcuBase* setup()
{
    bcu.begin(TestAppManufacturer, TestAppDeviceType, TestAppVersion);
    return &bcu;
}

void loop()
{}

void loop_noapp()
{}

namespace
{
    constexpr unsigned EepromStart = 0x100;
    constexpr unsigned EepromSize = 0x100;

    // Tables of the BCU1 user EEPROM
    constexpr unsigned AssocTabPtr = 0x111; //!< low byte of the address of the association table
    constexpr unsigned CommsTabPtr = 0x112; //!< low byte of the address of the communication object table
    constexpr unsigned AddrTable = 0x116;   //!< number of addresses incl. the own address, then 2 bytes per address
    constexpr unsigned AssocTable = 0x11C;  //!< number of associations, then (address index, object) pairs
    constexpr unsigned ObjectTable = 0x120; //!< number of objects, RAM flags pointer, then 3 bytes per object

    constexpr uint16_t OwnAddress = 0x1101; //!< 1.1.1
    constexpr uint8_t RamFlags = 0xD6;      //!< RAM address of the communication flags
    constexpr uint8_t ObjectValue = 0x54;   //!< RAM address of the value of object 0
    constexpr uint8_t ObjectConfig = 0xDF;  //!< update, transmit, write, read, communication enabled, low priority
} // namespace

std::vector<uint8_t> testAppEepromImage()
{
    std::vector<uint8_t> image(EepromSize, 0);
    image[AssocTabPtr - EepromStart] = AssocTable & 0xFF;
    image[CommsTabPtr - EepromStart] = ObjectTable & 0xFF;

    const uint16_t address = groupAddress(1, 0, 1);
    image[AddrTable - EepromStart] = 2;
    image[AddrTable - EepromStart + 1] = OwnAddress >> 8;
    image[AddrTable - EepromStart + 2] = OwnAddress & 0xFF;
    image[AddrTable - EepromStart + 3] = address >> 8;
    image[AddrTable - EepromStart + 4] = address & 0xFF;

    image[AssocTable - EepromStart] = 1;
    image[AssocTable - EepromStart + 1] = 1; // index of 1/0/1 in the address table
    image[AssocTable - EepromStart + 2] = TemperatureObject;

    image[ObjectTable - EepromStart] = 1;
    image[ObjectTable - EepromStart + 1] = RamFlags;
    image[ObjectTable - EepromStart + 2] = ObjectValue;
    image[ObjectTable - EepromStart + 3] = ObjectConfig;
    image[ObjectTable - EepromStart + 4] = BYTE_2;
    return image;
}

TestAppFixture::TestAppFixture()
{
    resetGlobalBcu(&bcu);
}
