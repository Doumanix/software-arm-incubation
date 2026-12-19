/*
 *  in16_device.cpp - Readable test steps for the in16 scenario catalogue
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16_device.h"
#include "app_in.h"
#include "config.h"
#include "sblib/digital_pin.h"
#include "sblib/timer.h"
#include "wait_hook.h"
#include <string>
#include "catch.hpp"

namespace
{
    // User EEPROM of MASK0701 from 0x3f00 (sblib/inc/sblib/eib/userEepromMASK0701.h:25); the images end with the
    // parameter segment of the application M-0083_A-0030-20-78A0 (0x4400, 1286 bytes), see in16_ets_image.cpp
    constexpr uint32_t EEPROM_IMAGE_START = 0x3F00;
    constexpr uint32_t EEPROM_IMAGE_END = 0x4400 + 1286 - 1;

    // Application ID 00 83 00 30 20 of the ETS download: manufacturer 0x0083 (MDT), device type 0x0030, version 0x20
    constexpr int32_t MANUFACTURER_ID = 0x0083;
    constexpr int32_t DEVICE_TYPE = 0x0030;
    constexpr int32_t APPLICATION_VERSION = 0x20;

    // Object table of MASK0701, see objectConfigAddress()
    constexpr uint32_t COMMS_TAB_ADDR_FIELD = 0x3F7C;
    constexpr uint32_t OBJECT_TABLE_HEADER_SIZE = 3;
    constexpr uint32_t OBJECT_ENTRY_SIZE = 4;
    constexpr uint32_t CONFIG_BYTE_IN_ENTRY = 2;

    uint32_t channelIndex(char channel)
    {
        REQUIRE(channel >= 'A');
        REQUIRE(static_cast<uint32_t>(channel - 'A') < IN16_CHANNELS);
        return static_cast<uint32_t>(channel - 'A');
    }

    void requireValidObject(uint32_t object)
    {
        REQUIRE(object < IN16_OBJECTS);
    }

    void requireValidSet(char set)
    {
        REQUIRE(set >= 'A');
        REQUIRE(set <= 'G');
    }
} // namespace

bool withinCatalogTolerance(uint32_t measuredMs, uint32_t nominalMs)
{
    uint32_t difference;
    if (measuredMs > nominalMs)
    {
        difference = measuredMs - nominalMs;
    }
    else
    {
        difference = nominalMs - measuredMs;
    }
    if (difference <= CATALOG_MIN_TOLERANCE_MS)
    {
        return true;
    }
    return difference * 100 <= nominalMs * CATALOG_TOLERANCE_PERCENT;
}

std::vector<uint8_t> counterData(uint32_t value)
{
    return {static_cast<uint8_t>(value >> 24), static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 8),
            static_cast<uint8_t>(value)};
}

EepromImage loadSetImage(char set)
{
    requireValidSet(set);
    return loadEepromImage(HOST_TEST_SOURCE_DIR "/images/set" + std::string(1, set) + ".eep.txt");
}

uint32_t objectConfigAddress(const EepromImage& image, uint32_t object)
{
    REQUIRE(image.startAddress == EEPROM_IMAGE_START);
    REQUIRE(image.bytes.size() == EEPROM_IMAGE_END - EEPROM_IMAGE_START + 1);
    const uint32_t field = COMMS_TAB_ADDR_FIELD - EEPROM_IMAGE_START;
    const uint32_t table = image.bytes[field] | (image.bytes[field + 1] << 8);
    REQUIRE(table >= EEPROM_IMAGE_START);
    REQUIRE(table <= EEPROM_IMAGE_END);
    REQUIRE(object < image.bytes[table - EEPROM_IMAGE_START]);
    const uint32_t address = table + OBJECT_TABLE_HEADER_SIZE + object * OBJECT_ENTRY_SIZE + CONFIG_BYTE_IN_ENTRY;
    REQUIRE(address <= EEPROM_IMAGE_END);
    return address;
}

In16Device::In16Device(char set, PowerUpTelegrams telegrams, const PowerUpInputs& inputs) :
    In16Device(loadSetImage(set), telegrams, inputs)
{
}

In16Device::In16Device(const EepromImage& setImage, PowerUpTelegrams telegrams, const PowerUpInputs& inputs) :
    ScenarioDevice(&bcu),
    image(setImage),
    clockStart(0)
{
    REQUIRE(image.startAddress == EEPROM_IMAGE_START);
    REQUIRE(image.bytes.size() == EEPROM_IMAGE_END - EEPROM_IMAGE_START + 1);
    REQUIRE(bcu.userEeprom->startAddr() == EEPROM_IMAGE_START);

    for (uint32_t c = 0; c < IN16_CHANNELS; c++)
    {
        digitalWrite(inputPins[c], bitIsSet(inputs.highMask, c));
    }

    // setup() of the application waits for the device start-up time in waitForInterrupt() (app_in.cpp:119-139),
    // where the simulated time advances (wait_hook.h); an input that changes during the start-up time changes there
    uint32_t changePin = 0;
    if (inputs.changeChannel != 0)
    {
        changePin = inputPins[channelIndex(inputs.changeChannel)];
    }
    bool changed = false;
    WaitHook change([&inputs, &changed, changePin](bool)
    {
        if ((inputs.changeChannel != 0) && !changed && (millis() >= inputs.changeAtMs))
        {
            digitalWrite(changePin, !digitalRead(changePin));
            changed = true;
        }
        return false;
    });

    startKeepingSent(image.bytes, MANUFACTURER_ID, DEVICE_TYPE, APPLICATION_VERSION);
    REQUIRE(bcu.applicationRunning());
    stampSent();
    if (telegrams == PowerUpTelegrams::Discard)
    {
        clearSent();
        resetClock();
    }
}

void In16Device::setInputPin(char channel, bool value)
{
    digitalWrite(inputPins[channelIndex(channel)], value);
    settle();
    stampSent();
}

void In16Device::setInput(char channel, bool value)
{
    // Debouncer::debounce() takes a value that stayed the same for the debounce time (sblib/src/debounce.cpp:22)
    setInputPin(channel, value);
    runFor(CATALOG_DEBOUNCE_MS);
}

void In16Device::edgeAt(char channel, bool value, uint32_t clockMs)
{
    REQUIRE(clockMs >= clock() + CATALOG_DEBOUNCE_MS);
    runUntil(clockMs - CATALOG_DEBOUNCE_MS);
    setInput(channel, value);
}

void In16Device::press(char channel, uint32_t holdMs)
{
    REQUIRE(holdMs >= CATALOG_DEBOUNCE_MS);
    setInput(channel, true);
    runFor(holdMs - CATALOG_DEBOUNCE_MS);
    setInput(channel, false);
}

void In16Device::receiveObject(uint32_t object, uint32_t value)
{
    receiveWrite(addressOf(object), value);
    stampSent();
}

void In16Device::receiveObjectResponse(uint32_t object, uint32_t value)
{
    receiveResponse(addressOf(object), value);
    stampSent();
}

void In16Device::readObject(uint32_t object)
{
    receiveRead(addressOf(object));
    stampSent();
}

void In16Device::runFor(uint32_t milliseconds)
{
    for (uint32_t i = 0; i < milliseconds; i++)
    {
        advanceTime(1);
        stampSent();
    }
}

void In16Device::runUntil(uint32_t clockMs)
{
    REQUIRE(clockMs >= clock());
    runFor(clockMs - clock());
}

void In16Device::resetClock()
{
    clockStart = millis();
}

uint32_t In16Device::clock() const
{
    return millis() - clockStart;
}

uint16_t In16Device::addressOf(uint32_t object) const
{
    requireValidObject(object);
    const uint16_t address = mask0701GroupAddressOfObject(image, object);
    INFO("object " << object << " has no group address in the image");
    REQUIRE(address != 0);
    return address;
}

std::vector<uint32_t> In16Device::sentOn(uint32_t object) const
{
    return sentValues(addressOf(object), APCI_GROUP_VALUE_WRITE_PDU);
}

std::vector<std::vector<uint8_t>> In16Device::sentDataOn(uint32_t object) const
{
    const uint16_t address = addressOf(object);
    std::vector<std::vector<uint8_t>> data;
    for (const SentTelegram& telegram : sentTelegrams())
    {
        if ((telegram.destination == address) && (telegram.apci == APCI_GROUP_VALUE_WRITE_PDU))
        {
            data.push_back(telegram.data);
        }
    }
    return data;
}

std::vector<uint32_t> In16Device::sentTimesOn(uint32_t object) const
{
    const uint16_t address = addressOf(object);
    const std::vector<SentTelegram>& sent = sentTelegrams();
    REQUIRE(times.size() == sent.size());
    std::vector<uint32_t> result;
    for (size_t i = 0; i < sent.size(); i++)
    {
        if ((sent[i].destination == address) && (sent[i].apci == APCI_GROUP_VALUE_WRITE_PDU))
        {
            result.push_back(times[i] - clockStart);
        }
    }
    return result;
}

size_t In16Device::readRequestsOn(uint32_t object) const
{
    return sentCount(addressOf(object), APCI_GROUP_VALUE_READ_PDU);
}

size_t In16Device::readRequests() const
{
    size_t count = 0;
    for (const SentTelegram& telegram : sentTelegrams())
    {
        if (telegram.apci == APCI_GROUP_VALUE_READ_PDU)
        {
            count++;
        }
    }
    return count;
}

uint32_t In16Device::objectValue(uint32_t object) const
{
    requireValidObject(object);
    return bcu.comObjects->objectRead(static_cast<int32_t>(object));
}

std::vector<uint32_t> In16Device::responsesOn(uint32_t object) const
{
    return sentValues(addressOf(object), APCI_GROUP_VALUE_RESPONSE_PDU);
}

std::vector<uint32_t> In16Device::sentTimes() const
{
    REQUIRE(times.size() == sentTelegrams().size());
    std::vector<uint32_t> result;
    for (const uint32_t time : times)
    {
        result.push_back(time - clockStart);
    }
    return result;
}

void In16Device::clearSent()
{
    ScenarioDevice::clearSent();
    times.clear();
}

void In16Device::stampSent()
{
    // Every telegram sent since the last call was sent at the current system time
    const size_t count = sentTelegrams().size();
    while (times.size() < count)
    {
        times.push_back(millis());
    }
}
