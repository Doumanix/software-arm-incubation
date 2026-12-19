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
    constexpr unsigned EEPROM_IMAGE_START = 0x3F00;
    constexpr unsigned EEPROM_IMAGE_END = 0x4400 + 1286 - 1;

    // Application ID 00 83 00 30 20 of the ETS download: manufacturer 0x0083 (MDT), device type 0x0030, version 0x20
    constexpr int MANUFACTURER_ID = 0x0083;
    constexpr int DEVICE_TYPE = 0x0030;
    constexpr int APPLICATION_VERSION = 0x20;

    // Object table of MASK0701, see objectConfigAddress()
    constexpr unsigned COMMS_TAB_ADDR_FIELD = 0x3F7C;
    constexpr unsigned OBJECT_TABLE_HEADER_SIZE = 3;
    constexpr unsigned OBJECT_ENTRY_SIZE = 4;
    constexpr unsigned CONFIG_BYTE_IN_ENTRY = 2;

    unsigned channelIndex(char channel)
    {
        REQUIRE(channel >= 'A');
        REQUIRE(static_cast<unsigned>(channel - 'A') < IN16_CHANNELS);
        return static_cast<unsigned>(channel - 'A');
    }

    void requireValidObject(unsigned object)
    {
        REQUIRE(object < IN16_OBJECTS);
    }

    void requireValidSet(char set)
    {
        REQUIRE(set >= 'A');
        REQUIRE(set <= 'G');
    }
} // namespace

bool withinCatalogTolerance(unsigned measuredMs, unsigned nominalMs)
{
    unsigned difference;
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

unsigned objectConfigAddress(const EepromImage& image, unsigned object)
{
    REQUIRE(image.startAddress == EEPROM_IMAGE_START);
    REQUIRE(image.bytes.size() == EEPROM_IMAGE_END - EEPROM_IMAGE_START + 1);
    const unsigned field = COMMS_TAB_ADDR_FIELD - EEPROM_IMAGE_START;
    const unsigned table = image.bytes[field] | (image.bytes[field + 1] << 8);
    REQUIRE(table >= EEPROM_IMAGE_START);
    REQUIRE(table <= EEPROM_IMAGE_END);
    REQUIRE(object < image.bytes[table - EEPROM_IMAGE_START]);
    const unsigned address = table + OBJECT_TABLE_HEADER_SIZE + object * OBJECT_ENTRY_SIZE + CONFIG_BYTE_IN_ENTRY;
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

    for (unsigned c = 0; c < IN16_CHANNELS; c++)
    {
        digitalWrite(inputPins[c], (inputs.highMask >> c) & 0x01);
    }

    // setup() of the application waits for the device start-up time in waitForInterrupt() (app_in.cpp:119-139),
    // where the simulated time advances (wait_hook.h); an input that changes during the start-up time changes there
    unsigned changePin = 0;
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

void In16Device::edgeAt(char channel, bool value, unsigned clockMs)
{
    REQUIRE(clockMs >= clock() + CATALOG_DEBOUNCE_MS);
    runUntil(clockMs - CATALOG_DEBOUNCE_MS);
    setInput(channel, value);
}

void In16Device::press(char channel, unsigned holdMs)
{
    REQUIRE(holdMs >= CATALOG_DEBOUNCE_MS);
    setInput(channel, true);
    runFor(holdMs - CATALOG_DEBOUNCE_MS);
    setInput(channel, false);
}

void In16Device::receiveObject(unsigned object, unsigned value)
{
    receiveWrite(addressOf(object), value);
    stampSent();
}

void In16Device::receiveObjectResponse(unsigned object, unsigned value)
{
    receiveResponse(addressOf(object), value);
    stampSent();
}

void In16Device::readObject(unsigned object)
{
    receiveRead(addressOf(object));
    stampSent();
}

void In16Device::runFor(unsigned milliseconds)
{
    for (unsigned i = 0; i < milliseconds; i++)
    {
        advanceTime(1);
        stampSent();
    }
}

void In16Device::runUntil(unsigned clockMs)
{
    REQUIRE(clockMs >= clock());
    runFor(clockMs - clock());
}

void In16Device::resetClock()
{
    clockStart = millis();
}

unsigned In16Device::clock() const
{
    return millis() - clockStart;
}

uint16_t In16Device::addressOf(unsigned object) const
{
    requireValidObject(object);
    const uint16_t address = mask0701GroupAddressOfObject(image, object);
    INFO("object " << object << " has no group address in the image");
    REQUIRE(address != 0);
    return address;
}

std::vector<unsigned> In16Device::sentOn(unsigned object) const
{
    return sentValues(addressOf(object), APCI_GROUP_VALUE_WRITE_PDU);
}

std::vector<std::vector<uint8_t>> In16Device::sentDataOn(unsigned object) const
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

std::vector<unsigned> In16Device::sentTimesOn(unsigned object) const
{
    const uint16_t address = addressOf(object);
    const std::vector<SentTelegram>& sent = sentTelegrams();
    REQUIRE(times.size() == sent.size());
    std::vector<unsigned> result;
    for (size_t i = 0; i < sent.size(); i++)
    {
        if ((sent[i].destination == address) && (sent[i].apci == APCI_GROUP_VALUE_WRITE_PDU))
        {
            result.push_back(times[i] - clockStart);
        }
    }
    return result;
}

size_t In16Device::readRequestsOn(unsigned object) const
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

unsigned In16Device::objectValue(unsigned object) const
{
    requireValidObject(object);
    return bcu.comObjects->objectRead(static_cast<int>(object));
}

std::vector<unsigned> In16Device::responsesOn(unsigned object) const
{
    return sentValues(addressOf(object), APCI_GROUP_VALUE_RESPONSE_PDU);
}

std::vector<unsigned> In16Device::sentTimes() const
{
    REQUIRE(times.size() == sentTelegrams().size());
    std::vector<unsigned> result;
    for (const unsigned time : times)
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
