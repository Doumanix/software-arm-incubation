/*
 *  test_start.cpp - The device without a valid application and the start of a valid one.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned SETTLE_MS = 10000;
    constexpr unsigned SLOW_STEP_MS = 1000;
    constexpr unsigned MS_PER_SECOND = 1000;
    constexpr unsigned MS_PER_MINUTE = 60000;
    constexpr unsigned STARTUP_DELAY_S = 3;

    const std::vector<GroupObjectSetup> IN_OPERATION_ONLY = {
            {OBJECT_IN_OPERATION, FLAGS_READ_COMM_TRANS, objectAddress(OBJECT_IN_OPERATION)}};

    /// The values of the telegrams "In operation" the device has sent
    std::vector<unsigned> inOperationValues(const In2Device& device)
    {
        return device.sentValues(objectAddress(OBJECT_IN_OPERATION), APCI_GROUP_VALUE_WRITE_PDU);
    }

    ParameterImage imageWithStartupDelay()
    {
        ParameterImage image;
        image.setWord(ParameterOffset::STARTUP_DELAY, STARTUP_DELAY_S);
        return image;
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Nothing is sent without a loaded application", "[start]")
{
    In2Device device;
    device.powerUp();
    device.advance(SETTLE_MS, SLOW_STEP_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Nothing is sent for the device type of another device", "[start]")
{
    ParameterImage image = imageWithStartupDelay();
    image.setOctet(ParameterOffset::DEVICE_TYPE, DEVICE_TYPE_OTHER);
    In2Device device;
    device.download(image, IN_OPERATION_ONLY);
    device.powerUp();
    device.advance(SETTLE_MS, SLOW_STEP_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Nothing is sent for a parameter segment that is too short", "[start]")
{
    ParameterImage image = imageWithStartupDelay();
    image.truncate(ParameterOffset::SEGMENT_SIZE - 1);
    In2Device device;
    device.download(image, IN_OPERATION_ONLY);
    device.powerUp();
    device.advance(SETTLE_MS, SLOW_STEP_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Nothing is sent while one of the interface objects 1 to 4 is not loaded", "[start]")
{
    const uint8_t object = GENERATE(1, 2, 3, 4);
    In2Device device;
    device.download(imageWithStartupDelay(), IN_OPERATION_ONLY);
    device.unload(object);
    device.powerUp();
    device.advance(SETTLE_MS, SLOW_STEP_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A loaded application sends In operation after the start-up delay", "[start]")
{
    In2Device device;
    device.download(imageWithStartupDelay(), IN_OPERATION_ONLY);
    device.powerUp();

    device.advance(STARTUP_DELAY_S * MS_PER_SECOND - 1);
    CHECK(device.sentCount() == 0);
    device.advance(1);
    CHECK(inOperationValues(device) == std::vector<unsigned>{1});
    device.advance(SETTLE_MS, SLOW_STEP_MS);
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Without a start-up delay In operation is sent at once", "[start]")
{
    ParameterImage image;
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    In2Device device;
    device.download(image, IN_OPERATION_ONLY);
    device.powerUpKeepingSent();
    CHECK(inOperationValues(device) == std::vector<unsigned>{1});
}

TEST_CASE_METHOD(In2TestFixture, "In operation is sent again every cycle time", "[start]")
{
    constexpr unsigned CYCLE_MINUTES = 2;
    ParameterImage image = imageWithStartupDelay();
    image.setWord(ParameterOffset::OPERATION_CYCLE, CYCLE_MINUTES);
    In2Device device;
    device.download(image, IN_OPERATION_ONLY);
    device.powerUp();

    device.advance(STARTUP_DELAY_S * MS_PER_SECOND, SLOW_STEP_MS);
    CHECK(inOperationValues(device).size() == 1);
    device.advance(CYCLE_MINUTES * MS_PER_MINUTE - SLOW_STEP_MS, SLOW_STEP_MS);
    CHECK(inOperationValues(device).size() == 1);
    device.advance(SLOW_STEP_MS, SLOW_STEP_MS);
    CHECK(inOperationValues(device).size() == 2);
    device.advance(CYCLE_MINUTES * MS_PER_MINUTE, SLOW_STEP_MS);
    CHECK(inOperationValues(device).size() == 3);
}

TEST_CASE_METHOD(In2TestFixture, "The parameters are read again after the application did not run", "[start]")
{
    constexpr unsigned NEW_STARTUP_DELAY_S = 5;
    In2Device device;
    device.download(imageWithStartupDelay(), IN_OPERATION_ONLY);
    device.powerUp();
    device.advance(STARTUP_DELAY_S * MS_PER_SECOND);
    REQUIRE(inOperationValues(device).size() == 1);

    // a download writes the parameters while the application does not run
    device.stopApplication();
    device.changeParameter(ParameterOffset::STARTUP_DELAY + 1, NEW_STARTUP_DELAY_S);
    device.advance(1); // the application reads the parameters and starts the delay
    device.advance(NEW_STARTUP_DELAY_S * MS_PER_SECOND - 1);
    CHECK(inOperationValues(device).size() == 1);
    device.advance(1);
    CHECK(inOperationValues(device).size() == 2);
}
