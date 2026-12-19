/*
 *  in8_device.cpp - Readable test steps for the in8 scenario catalogue
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in8_device.h"
#include "app_in8.h"
#include "params.h"
#include "sblib/digital_pin.h"
#include "sblib/timer.h"
#include "wait_hook.h"
#include "catch.hpp"
#include <cstring>

namespace
{
    constexpr uint32_t EEPROM_IMAGE_START = 0x100;
    constexpr uint32_t EEPROM_IMAGE_SIZE = 0x100;

    // bcu.begin(4, 0x7054, 2) in setup() of the application (app_main.cpp:142), V: device type 0x7054, version 2
    constexpr int32_t MANUFACTURER_ID = 4;
    constexpr int32_t DEVICE_TYPE = 0x7054;
    constexpr int32_t APPLICATION_VERSION = 2;

    // Layout of the default image of the ETS product database (ets2.vd_, SHA-256
    // 65B8BD379F00B4B07D0493C7218FCB2B938EA5D9B909B7FCC75FFB8D3B27C029), program "Universal Eingang 705402":
    // ADDRESS_TAB_SIZE 55, ASSOCTAB_ADDRESS 0x14D, ASSOCTAB_SIZE 55, COMMSTAB_ADDRESS 0x184
    constexpr uint32_t ADDR_TABLE_COUNT = 0x116;  //!< number of addresses incl. the own address, then 2 bytes each
    constexpr uint32_t ADDR_TABLE_SIZE = 55;
    constexpr uint32_t ASSOC_TABLE = 0x14D;      //!< number of associations, then (address index, object) pairs
    constexpr uint32_t ASSOC_TABLE_SIZE = 55;
    constexpr uint32_t OBJECT_TABLE = 0x184;     //!< number of objects, RAM pointer, then 3 bytes per object
    constexpr uint32_t OBJECT_TYPE_OFFSET = 2;    //!< type byte inside the 3 bytes of an object
    constexpr uint32_t MAX_ADDRESSES = (ADDR_TABLE_SIZE - 1) / 2;
    constexpr uint32_t MAX_ASSOCIATIONS = (ASSOC_TABLE_SIZE - 1) / 2;
    constexpr uint16_t OWN_ADDRESS = 0x1101;

    // Object types of V (communication objects of PROGRAM_ID 160243): 1 bit by default, the dimming object 8 + c is a
    // 4 bit object (V object 177758, type 3), the value object c of the dim encoder a 1 byte object (V 177645, type 7)
    constexpr uint8_t OBJECT_TYPE_4_BIT = 3;
    constexpr uint8_t OBJECT_TYPE_1_BYTE = 7;

    // Parameter locations used by the scenarios
    constexpr uint32_t RATE_LIMIT_BYTE = 0x110;      //!< bit 3: 0 rate limit enabled, 1 disabled
    constexpr uint32_t RATE_LIMIT_BIT = 3;
    constexpr uint32_t FUNCTION_BYTES = 0x1CE;     //!< function of input n at 0x1CE + c / 2
    constexpr uint32_t FUNCTION_MASK = 0x0F;       //!< function of an odd input in the low nibble
    constexpr uint32_t FUNCTION_SHIFT = 4;         //!< function of an even input in the high nibble
    constexpr uint32_t DEBOUNCE_TIME = 0x1D2;      //!< factor * 0.5 ms
    constexpr uint32_t TELEGRAMS_PER_17_S = 0x1D3;
    constexpr uint32_t RETURN_DELAY_FACTOR = 0x1D4; //!< bits 6..0
    constexpr uint32_t INPUT_PARAMETERS = 0x1D5;   //!< P0..P3 of input n at 0x1D5 + 4 * c
    constexpr uint32_t FIRST_TIME_BASE = 0x1F6;
    constexpr uint32_t LAST_TIME_BASE = 0x1FE;      //!< upper half: base of the delay after bus voltage return

    // Function of an input
    constexpr uint32_t FUNCTION_DIM = 2;
    constexpr uint32_t FUNCTION_DIM_ENCODER = 4;

    // Values common to all parameter sets
    constexpr uint8_t CATALOG_DEBOUNCE_FACTOR = 0x0A;
    constexpr uint8_t CATALOG_TELEGRAMS_PER_17_S = 0x1E;
    constexpr uint8_t CATALOG_RETURN_DELAY_FACTOR = 0x03;

    // Default image of the ETS product database for the EEPROM range 0x100..0x1FF (EEPROM_DATA of PROGRAM_ID 160243)
    const uint8_t defaultImage[EEPROM_IMAGE_SIZE] =
    {
        0xff, 0x00, 0x00, 0x00, 0x0a, 0x70, 0x53, 0x00, 0xff, 0x00, 0x40, 0x00, 0x00, 0xfb, 0xe0, 0x63,
        0x8f, 0x4d, 0x84, 0xd4, 0x00, 0x00, 0x01, 0xff, 0xff, 0x00, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00,
        0x04, 0x00, 0x05, 0x00, 0x06, 0x00, 0x07, 0x00, 0x08, 0x00, 0x09, 0x00, 0x0a, 0x00, 0x0b, 0x00,
        0x0c, 0x00, 0x0d, 0x00, 0x0e, 0x00, 0x0f, 0x00, 0x10, 0x00, 0x11, 0x00, 0x12, 0x00, 0x13, 0x00,
        0x14, 0x00, 0x15, 0x00, 0x16, 0x00, 0x17, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x10, 0x01, 0x00,
        0x02, 0x01, 0x03, 0x02, 0x04, 0x03, 0x05, 0x04, 0x06, 0x05, 0x07, 0x06, 0x08, 0x07, 0x09, 0x08,
        0x0a, 0x09, 0x0b, 0x0a, 0x0c, 0x0b, 0x0d, 0x0c, 0x0e, 0x0d, 0x0f, 0x0e, 0x10, 0x0f, 0x11, 0x10,
        0x12, 0x11, 0x13, 0x12, 0x14, 0x13, 0x15, 0x14, 0x16, 0x15, 0x17, 0x16, 0x18, 0x17, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x18, 0xd1, 0x53, 0xd7, 0x00, 0x54, 0xd7, 0x00, 0x55, 0xd7, 0x00, 0x56,
        0xd7, 0x00, 0x57, 0xd7, 0x00, 0x58, 0xd7, 0x00, 0x59, 0xd7, 0x00, 0x5a, 0xd7, 0x00, 0x5b, 0xd7,
        0x00, 0x5d, 0xd7, 0x00, 0x5f, 0xd7, 0x00, 0x61, 0xd7, 0x00, 0x63, 0xd7, 0x00, 0x65, 0xd7, 0x00,
        0x67, 0xd7, 0x00, 0x69, 0xd7, 0x00, 0x6b, 0xd7, 0x00, 0x6c, 0xd7, 0x00, 0x6d, 0xd7, 0x00, 0x6e,
        0xd7, 0x00, 0x6f, 0xd7, 0x00, 0x70, 0xd7, 0x00, 0x71, 0xd7, 0x00, 0x72, 0xd7, 0x00, 0x11, 0x11,
        0x11, 0x11, 0x3c, 0x05, 0x04, 0xb0, 0x0a, 0x06, 0x03, 0xb0, 0x0a, 0x06, 0x03, 0xb0, 0x0a, 0x06,
        0x03, 0xb0, 0x0a, 0x06, 0x03, 0xb0, 0x0a, 0x06, 0x03, 0xb0, 0x0a, 0x06, 0x03, 0xb0, 0x0a, 0x06,
        0x03, 0xb0, 0x0a, 0x06, 0x03, 0x73, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50,
    };

    void requireValidInput(uint32_t input)
    {
        REQUIRE(input >= 1);
        REQUIRE(input <= IN8_INPUTS);
    }

    void requireValidObject(uint32_t object)
    {
        REQUIRE(object < IN8_OBJECTS);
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
    return difference * 100 <= nominalMs * CATALOG_TOLERANCE_PERCENT;
}

// ---------------------------------------------------------------------------------------------------------------------
// In8Config
// ---------------------------------------------------------------------------------------------------------------------

In8Config::In8Config() :
    image(defaultImage, defaultImage + EEPROM_IMAGE_SIZE)
{
    image[DEBOUNCE_TIME - EEPROM_IMAGE_START] = CATALOG_DEBOUNCE_FACTOR;
    image[TELEGRAMS_PER_17_S - EEPROM_IMAGE_START] = CATALOG_TELEGRAMS_PER_17_S;
    rateLimitEnabled(false);
    image[RETURN_DELAY_FACTOR - EEPROM_IMAGE_START] = CATALOG_RETURN_DELAY_FACTOR;
    for (uint32_t address = FIRST_TIME_BASE; address <= LAST_TIME_BASE; address++)
    {
        image[address - EEPROM_IMAGE_START] = 0;
    }
    functions(0, 0, 0, 0);
}

In8Config& In8Config::functions(uint8_t byte1CE, uint8_t byte1CF, uint8_t byte1D0, uint8_t byte1D1)
{
    image[FUNCTION_BYTES - EEPROM_IMAGE_START] = byte1CE;
    image[FUNCTION_BYTES + 1 - EEPROM_IMAGE_START] = byte1CF;
    image[FUNCTION_BYTES + 2 - EEPROM_IMAGE_START] = byte1D0;
    image[FUNCTION_BYTES + 3 - EEPROM_IMAGE_START] = byte1D1;
    return *this;
}

In8Config& In8Config::input(uint32_t input, uint8_t p0, uint8_t p1, uint8_t p2, uint8_t p3)
{
    requireValidInput(input);
    const uint32_t first = INPUT_PARAMETERS + 4 * (input - 1) - EEPROM_IMAGE_START;
    image[first] = p0;
    image[first + 1] = p1;
    image[first + 2] = p2;
    image[first + 3] = p3;
    return *this;
}

In8Config& In8Config::byteAt(uint32_t address, uint8_t value)
{
    const bool timeBase = (address >= FIRST_TIME_BASE) && (address <= LAST_TIME_BASE);
    REQUIRE((timeBase || (address == RETURN_DELAY_FACTOR)));
    image[address - EEPROM_IMAGE_START] = value;
    return *this;
}

In8Config& In8Config::rateLimitEnabled(bool enabled)
{
    uint8_t& byte = image[RATE_LIMIT_BYTE - EEPROM_IMAGE_START];
    if (enabled)
    {
        byte &= static_cast<uint8_t>(~(1u << RATE_LIMIT_BIT));
    }
    else
    {
        byte |= static_cast<uint8_t>(1u << RATE_LIMIT_BIT);
    }
    return *this;
}

uint32_t In8Config::functionOf(uint32_t input) const
{
    const uint32_t c = input - 1;
    const uint8_t byte = image[FUNCTION_BYTES + c / 2 - EEPROM_IMAGE_START];
    if ((input & 1) != 0)
    {
        return byte & FUNCTION_MASK;
    }
    return byte >> FUNCTION_SHIFT;
}

std::vector<uint8_t> In8Config::eepromImage() const
{
    std::vector<uint8_t> result(image);

    // Every object has its group address of the scenarios; the addresses are sorted by object number already
    REQUIRE(IN8_OBJECTS + 1 <= MAX_ADDRESSES);
    REQUIRE(IN8_OBJECTS <= MAX_ASSOCIATIONS);
    std::memset(&result[ADDR_TABLE_COUNT - EEPROM_IMAGE_START], 0, ADDR_TABLE_SIZE);
    std::memset(&result[ASSOC_TABLE - EEPROM_IMAGE_START], 0, ASSOC_TABLE_SIZE);

    result[ADDR_TABLE_COUNT - EEPROM_IMAGE_START] = static_cast<uint8_t>(IN8_OBJECTS + 1);
    result[ADDR_TABLE_COUNT - EEPROM_IMAGE_START + 1] = highOctet(OWN_ADDRESS);
    result[ADDR_TABLE_COUNT - EEPROM_IMAGE_START + 2] = lowOctet(OWN_ADDRESS);
    result[ASSOC_TABLE - EEPROM_IMAGE_START] = static_cast<uint8_t>(IN8_OBJECTS);
    for (uint32_t object = 0; object < IN8_OBJECTS; object++)
    {
        const uint16_t address = in8ObjectAddress(object);
        result[ADDR_TABLE_COUNT - EEPROM_IMAGE_START + 3 + 2 * object] = highOctet(address);
        result[ADDR_TABLE_COUNT - EEPROM_IMAGE_START + 4 + 2 * object] = lowOctet(address);
        // Address index 0 is the own address
        result[ASSOC_TABLE - EEPROM_IMAGE_START + 1 + 2 * object] = static_cast<uint8_t>(object + 1);
        result[ASSOC_TABLE - EEPROM_IMAGE_START + 2 + 2 * object] = static_cast<uint8_t>(object);
    }

    // The ETS sets the object types for the function of each input
    for (uint32_t n = 1; n <= IN8_INPUTS; n++)
    {
        const uint32_t function = functionOf(n);
        if (function == FUNCTION_DIM)
        {
            result[OBJECT_TABLE - EEPROM_IMAGE_START + 2 + 3 * secondaryObject(n) + OBJECT_TYPE_OFFSET] =
                    OBJECT_TYPE_4_BIT;
        }
        if (function == FUNCTION_DIM_ENCODER)
        {
            result[OBJECT_TABLE - EEPROM_IMAGE_START + 2 + 3 * primaryObject(n) + OBJECT_TYPE_OFFSET] =
                    OBJECT_TYPE_1_BYTE;
        }
    }
    return result;
}

In8Config In8Config::setA()
{
    // Set A (switching)
    In8Config config;
    config.functions(0x11, 0x11, 0x11, 0x01);
    config.input(1, 0x00, 0x00, 0x96, 0x00);
    config.input(2, 0x00, 0x00, 0x0C, 0x00);
    config.input(3, 0x0C, 0x03, 0x96, 0x00);
    config.input(4, 0x04, 0x03, 0x06, 0x00);
    config.input(5, 0x40, 0x00, 0x96, 0x00);
    config.input(6, 0x80, 0x00, 0x96, 0x00);
    config.input(7, 0xC0, 0x00, 0x96, 0x00);
    config.byteAt(0x1F7, 0x30);
    config.byteAt(0x1F8, 0x03);
    config.byteAt(0x1FB, 0x40);
    config.byteAt(0x1FC, 0x0F);
    return config;
}

In8Config In8Config::setB()
{
    // Set B (dimming), all time bases 0
    In8Config config;
    config.functions(0x22, 0x22, 0x22, 0x00);
    config.input(1, 0x08, 0x13, 0x04, 0x00);
    config.input(2, 0x1C, 0x11, 0x04, 0x83);
    config.input(3, 0x20, 0x0B, 0x84, 0x00);
    config.input(4, 0xB9, 0xE1, 0x04, 0x00);
    config.input(5, 0x4A, 0x4A, 0x04, 0x00);
    config.input(6, 0x0D, 0x13, 0x04, 0x03);
    return config;
}

In8Config In8Config::setC()
{
    // Set C (blind), all time bases 0
    In8Config config;
    config.functions(0x33, 0x33, 0x33, 0x33);
    config.input(1, 0x00, 0x04, 0x14, 0x20);
    config.input(2, 0x80, 0x04, 0x14, 0x10);
    config.input(3, 0x40, 0x04, 0x14, 0x30);
    config.input(4, 0x00, 0x00, 0x14, 0x28);
    config.input(5, 0x00, 0x00, 0x14, 0x38);
    config.input(6, 0x19, 0x04, 0x14, 0x20);
    config.input(7, 0x32, 0x04, 0x14, 0x20);
    config.input(8, 0x01, 0x00, 0x14, 0x28);
    return config;
}

In8Config In8Config::setD()
{
    // Set D (dim encoder)
    In8Config config;
    config.functions(0x44, 0x44, 0x44, 0x00);
    config.input(1, 0xAC, 0x04, 0x64, 0x03);
    config.input(2, 0xA8, 0x80, 0x32, 0x03);
    config.input(3, 0x0C, 0x8C, 0xC8, 0x14);
    config.input(4, 0x54, 0x04, 0x64, 0x03);
    config.input(5, 0xAD, 0x01, 0x64, 0x03);
    config.input(6, 0x0E, 0xB1, 0xC8, 0x14);
    config.byteAt(0x1F8, 0x02);
    return config;
}

In8Config In8Config::setE()
{
    // Set E (lock of switching)
    In8Config config;
    config.functions(0x11, 0x11, 0x00, 0x00);
    config.input(1, 0x1D, 0x03, 0x96, 0x02);
    config.input(2, 0x32, 0x00, 0x96, 0x03);
    config.input(3, 0x0D, 0x03, 0x96, 0x00);
    config.input(4, 0x00, 0x00, 0x96, 0x00);
    config.byteAt(0x1F6, 0x30);
    config.byteAt(0x1F7, 0x30);
    config.byteAt(0x1FA, 0x40);
    config.byteAt(0x1FB, 0x40);
    return config;
}

In8Config In8Config::setF()
{
    // Set F (power-up): delay 1.04 s * 3, rate limit 30 per 17 s enabled
    In8Config config;
    config.functions(0x11, 0x01, 0x00, 0x00);
    config.input(1, 0xC0, 0x00, 0x96, 0x00);
    config.input(2, 0x40, 0x00, 0x96, 0x00);
    config.input(3, 0x00, 0x00, 0x96, 0x00);
    config.byteAt(0x1FE, 0x30);
    config.byteAt(0x1D4, 0x03);
    config.rateLimitEnabled(true);
    return config;
}

// ---------------------------------------------------------------------------------------------------------------------
// In8Device
// ---------------------------------------------------------------------------------------------------------------------

In8Device::In8Device(const In8Config& config, PowerUpTelegrams telegrams, const PowerUpInputs& inputs) :
    ScenarioDevice(&bcu),
    clockStart(0)
{
    REQUIRE(bcu.userEeprom->startAddr() == EEPROM_IMAGE_START);
    for (uint32_t n = 1; n <= IN8_INPUTS; n++)
    {
        digitalWrite(inputPins[n - 1], bitIsSet(inputs.highMask, n - 1));
    }

    // setup() of the application waits for the power-up delay in waitForInterrupt(), where the simulated time
    // advances (wait_hook.h); an input that changes during the delay changes in this wait
    bool changed = false;
    WaitHook change([&inputs, &changed](bool)
    {
        if ((inputs.changeInput != 0) && !changed && (millis() >= inputs.changeAtMs))
        {
            const uint32_t pin = inputPins[inputs.changeInput - 1];
            digitalWrite(pin, !digitalRead(pin));
            changed = true;
        }
        return false;
    });
    if (inputs.changeInput != 0)
    {
        requireValidInput(inputs.changeInput);
    }

    startKeepingSent(config.eepromImage(), MANUFACTURER_ID, DEVICE_TYPE, APPLICATION_VERSION);
    stampSent();
    if (telegrams == PowerUpTelegrams::Discard)
    {
        clearSent();
        resetClock();
    }
}

void In8Device::setInputPin(uint32_t input, bool value)
{
    requireValidInput(input);
    digitalWrite(inputPins[input - 1], value);
    settle();
    stampSent();
}

void In8Device::setInput(uint32_t input, bool value)
{
    // Debouncer::debounce() takes a value that stayed the same for the debounce time
    setInputPin(input, value);
    runFor(CATALOG_DEBOUNCE_MS);
}

void In8Device::edgeAt(uint32_t input, bool value, uint32_t clockMs)
{
    REQUIRE(clockMs >= clock() + CATALOG_DEBOUNCE_MS);
    runUntil(clockMs - CATALOG_DEBOUNCE_MS);
    setInput(input, value);
}

void In8Device::receiveObject(uint32_t object, uint32_t value)
{
    requireValidObject(object);
    receiveWrite(in8ObjectAddress(object), value);
    stampSent();
}

void In8Device::runFor(uint32_t milliseconds)
{
    for (uint32_t i = 0; i < milliseconds; i++)
    {
        advanceTime(1);
        stampSent();
    }
}

void In8Device::runUntil(uint32_t clockMs)
{
    REQUIRE(clockMs >= clock());
    runFor(clockMs - clock());
}

void In8Device::resetClock()
{
    clockStart = millis();
}

uint32_t In8Device::clock() const
{
    return millis() - clockStart;
}

std::vector<uint32_t> In8Device::sentOn(uint32_t object) const
{
    requireValidObject(object);
    return sentValues(in8ObjectAddress(object), APCI_GROUP_VALUE_WRITE_PDU);
}

std::vector<uint32_t> In8Device::sentTimesOn(uint32_t object) const
{
    requireValidObject(object);
    const std::vector<SentTelegram>& sent = sentTelegrams();
    REQUIRE(sentTimes.size() == sent.size());
    std::vector<uint32_t> times;
    for (size_t i = 0; i < sent.size(); i++)
    {
        if ((sent[i].destination == in8ObjectAddress(object)) && (sent[i].apci == APCI_GROUP_VALUE_WRITE_PDU))
        {
            times.push_back(sentTimes[i] - clockStart);
        }
    }
    return times;
}

size_t In8Device::sentCountOn(uint32_t firstObject, uint32_t lastObject) const
{
    requireValidObject(firstObject);
    requireValidObject(lastObject);
    size_t count = 0;
    for (uint32_t object = firstObject; object <= lastObject; object++)
    {
        count += sentCount(in8ObjectAddress(object), APCI_GROUP_VALUE_WRITE_PDU);
    }
    return count;
}

uint32_t In8Device::firstSentTime() const
{
    REQUIRE(!sentTimes.empty());
    REQUIRE(sentTimes.size() == sentTelegrams().size());
    return sentTimes.front() - clockStart;
}

void In8Device::clearSent()
{
    ScenarioDevice::clearSent();
    sentTimes.clear();
}

void In8Device::stampSent()
{
    // Every telegram sent since the last call was sent at the current system time
    const size_t count = sentTelegrams().size();
    while (sentTimes.size() < count)
    {
        sentTimes.push_back(millis());
    }
}
