/*
 *  test_app.h - Minimal BCU1 application for the host test of ScenarioDevice
 *
 *  Copyright (c) 2026 Doumanix <doumanix@gmx.de>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef TEST_APP_H_
#define TEST_APP_H_

#include "host_test.h"
#include <sblib/eibBCU1.h>
#include <cstdint>
#include <vector>

constexpr int TestAppManufacturer = 0x0004;
constexpr int TestAppDeviceType = 0x2060;
constexpr int TestAppVersion = 0x01;

/** Communication object 0 of the application: 2 bytes (DPT 9), read and write enabled, on group address 1/0/1. */
constexpr int TemperatureObject = 0;

extern BCU1 bcu;

/** EEPROM image from 0x100 with the address, association and communication object tables of the application. */
std::vector<uint8_t> testAppEepromImage();

/** @brief Restores the emulated power-on state and the global BCU before each test case. */
struct TestAppFixture : HostTestFixture
{
    TestAppFixture();
};

#endif /* TEST_APP_H_ */
