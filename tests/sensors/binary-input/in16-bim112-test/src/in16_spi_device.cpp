/*
 *  in16_spi_device.cpp - Test steps for the in16 variant BI8_2TE_SPI (SPI_IO_2TE) on the 2TE boards
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16_spi_device.h"
#include "app_in.h"
#include "spi_2te_board.h"
#include "sblib/timer.h"
#include "wait_hook.h"
#include "catch.hpp"

namespace
{
    // User EEPROM of MASK0701 from 0x3f00 (sblib/inc/sblib/eib/userEepromMASK0701.h:25) up to the end of the
    // parameter segment AS-4400 of the application M-0083_A-0031-20-2DF5 (0x4400, 694 bytes)
    constexpr uint32_t EEPROM_IMAGE_START = 0x3F00;
    constexpr uint32_t PARAMETER_SEGMENT_START = 0x4400;
    constexpr uint32_t PARAMETER_SEGMENT_SIZE = 694;
    constexpr uint32_t EEPROM_IMAGE_END = PARAMETER_SEGMENT_START + PARAMETER_SEGMENT_SIZE - 1;

    // Application ID of M-0083_A-0031-20-2DF5: manufacturer 0x0083 (MDT), ApplicationNumber 49, ApplicationVersion 32
    constexpr int32_t MANUFACTURER_ID = 0x0083;
    constexpr int32_t DEVICE_TYPE = 0x0031;
    constexpr int32_t APPLICATION_VERSION = 0x20;

    // P-6296 start-up timeout, 2 bytes at offset 0x2A6 of the parameter segment (M-0083_A-0031-20-2DF5)
    constexpr uint32_t STARTUP_TIMEOUT = PARAMETER_SEGMENT_START + 0x2A6;

    // Objects of the channels and their group addresses in images/bi8_defaults.eep.txt: the association table of the
    // product database links object 5c to entry c + 1 of the address table, which is 3/1/c
    constexpr uint32_t OBJECTS_PER_CHANNEL = 5;
    constexpr unsigned GROUP_MAIN = 3;
    constexpr unsigned GROUP_MIDDLE = 1;

    uint32_t switchObject(const uint32_t channel)
    {
        REQUIRE(channel < SPI_CHANNELS);
        return channel * OBJECTS_PER_CHANNEL;
    }
} // namespace

EepromImage loadSpiImage()
{
    EepromImage image = loadEepromImage(HOST_TEST_SOURCE_DIR "/images/bi8_defaults.eep.txt");
    REQUIRE(image.startAddress == EEPROM_IMAGE_START);
    REQUIRE(image.bytes.size() == EEPROM_IMAGE_END - EEPROM_IMAGE_START + 1);
    return image;
}

EepromImage loadSpiImageWithoutStartUpTime()
{
    EepromImage image = loadSpiImage();
    image.bytes[STARTUP_TIMEOUT - EEPROM_IMAGE_START] = 0;
    image.bytes[STARTUP_TIMEOUT + 1 - EEPROM_IMAGE_START] = 0;
    return image;
}

In16SpiDevice::In16SpiDevice(const EepromImage& image, const SpiPowerUp& powerUp) :
    ScenarioDevice(&bcu)
{
    spi2teBoard.reset();
    spi2teBoard.setInputs(powerUp.inputs);

    // setup() of the application waits for the start-up time in waitForInterrupt() (app_in.cpp, initApplication()),
    // where the simulated time advances (wait_hook.h)
    bool changed = false;
    bool ledsTaken = false;
    WaitHook startUp(
            [this, &powerUp, &changed, &ledsTaken](bool)
            {
                if ((powerUp.changeAtMs != 0) && !changed && (millis() >= powerUp.changeAtMs))
                {
                    spi2teBoard.setInputs(powerUp.changedInputs);
                    changed = true;
                }
                if ((powerUp.ledsAtMs != 0) && !ledsTaken && (millis() >= powerUp.ledsAtMs))
                {
                    startUpLeds = spi2teBoard.leds();
                    ledsTaken = true;
                }
                return false;
            });

    startKeepingSent(image.bytes, MANUFACTURER_ID, DEVICE_TYPE, APPLICATION_VERSION);
    REQUIRE(bcu.applicationRunning());
}

void In16SpiDevice::setInputs(const uint8_t levels)
{
    spi2teBoard.setInputs(levels);
    settle();
}

void In16SpiDevice::runFor(const uint32_t milliseconds)
{
    for (uint32_t i = 0; i < milliseconds; i++)
    {
        advanceTime(1);
    }
}

std::vector<unsigned> In16SpiDevice::sentOn(const uint32_t channel) const
{
    REQUIRE(channel < SPI_CHANNELS);
    return sentValues(groupAddress(GROUP_MAIN, GROUP_MIDDLE, channel), APCI_GROUP_VALUE_WRITE_PDU);
}

uint32_t In16SpiDevice::switchObjectValue(const uint32_t channel) const
{
    return bcu.comObjects->objectRead(static_cast<int32_t>(switchObject(channel)));
}

uint8_t In16SpiDevice::ledsInStartUp() const
{
    return startUpLeds;
}
