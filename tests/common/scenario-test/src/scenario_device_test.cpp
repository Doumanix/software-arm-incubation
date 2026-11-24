/*
 *  scenario_device_test.cpp - Host test of ScenarioDevice with the minimal BCU1 application
 *
 *  Copyright (c) 2026 Doumanix <doumanix@gmx.de>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "test_app.h"
#include "scenario_device.h"
#include <sblib/eib/datapoint_types.h>
#include "catch.hpp"

SCENARIO("A 2 byte object receives a DPT 9 value", "[scenario-device]")
{
    TestAppFixture fixture;
    ScenarioDevice device(&bcu);
    device.start(testAppEepromImage(), TestAppManufacturer, TestAppDeviceType, TestAppVersion);

    GIVEN("the application has started")
    {
        const uint16_t address = groupAddress(1, 0, 1);
        const uint16_t temperature = floatToDpt9(2150); // 21.50 degrees Celsius
        const std::vector<uint8_t> data = {static_cast<uint8_t>(temperature >> 8),
                                           static_cast<uint8_t>(temperature & 0xFF)};

        WHEN("a group write with the two data bytes arrives on 1/0/1")
        {
            device.receiveWriteData(address, data);

            THEN("the object holds the value")
            {
                CHECK(bcu.comObjects->objectRead(TemperatureObject) == temperature);
                CHECK(dpt9ToFloat(static_cast<unsigned short>(bcu.comObjects->objectRead(TemperatureObject))) == 2150);
                CHECK(device.sentCount() == 0);
            }

            AND_WHEN("a read request arrives on 1/0/1")
            {
                device.receiveRead(address);

                THEN("the device responds with the two data bytes")
                {
                    REQUIRE(device.sentCount(address, APCI_GROUP_VALUE_RESPONSE_PDU) == 1);
                    REQUIRE(device.sentCount() == 1);
                    CHECK(device.sentTelegrams()[0].data == data);
                    CHECK(device.sentValues(address, APCI_GROUP_VALUE_RESPONSE_PDU) == std::vector<unsigned>{data[0]});
                }
            }
        }
    }
}
