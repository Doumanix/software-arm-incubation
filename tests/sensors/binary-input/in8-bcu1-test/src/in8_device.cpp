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
    constexpr unsigned EepromStart = 0x100;
    constexpr unsigned EepromSize = 0x100;

    // bcu.begin(4, 0x7054, 2) in setup() of the application (app_main.cpp:142), V: device type 0x7054, version 2
    constexpr int Manufacturer = 4;
    constexpr int DeviceType = 0x7054;
    constexpr int Version = 2;

    // Layout of the default image of the ETS product database (ets2.vd_, SHA-256
    // 65B8BD379F00B4B07D0493C7218FCB2B938EA5D9B909B7FCC75FFB8D3B27C029), program "Universal Eingang 705402":
    // ADDRESS_TAB_SIZE 55, ASSOCTAB_ADDRESS 0x14D, ASSOCTAB_SIZE 55, COMMSTAB_ADDRESS 0x184
    constexpr unsigned AddrTableCount = 0x116;  //!< number of addresses incl. the own address, then 2 bytes per address
    constexpr unsigned AddrTableSize = 55;
    constexpr unsigned AssocTable = 0x14D;      //!< number of associations, then (address index, object) pairs
    constexpr unsigned AssocTableSize = 55;
    constexpr unsigned ObjectTable = 0x184;     //!< number of objects, RAM pointer, then 3 bytes per object
    constexpr unsigned ObjectTypeOffset = 2;    //!< type byte inside the 3 bytes of an object
    constexpr unsigned MaxAddresses = (AddrTableSize - 1) / 2;
    constexpr unsigned MaxAssociations = (AssocTableSize - 1) / 2;
    constexpr uint16_t OwnAddress = 0x1101;

    // Object types of V (communication objects of PROGRAM_ID 160243): 1 bit by default, the dimming object 8 + c is a
    // 4 bit object (V object 177758, type 3), the value object c of the dim encoder a 1 byte object (V 177645, type 7)
    constexpr uint8_t ObjectType4Bit = 3;
    constexpr uint8_t ObjectType1Byte = 7;

    // Parameter locations of the catalogue, section 2
    constexpr unsigned RateLimitByte = 0x110;      //!< bit 3: 0 rate limit enabled, 1 disabled
    constexpr unsigned RateLimitBit = 3;
    constexpr unsigned FunctionBytes = 0x1CE;     //!< function of input n at 0x1CE + c / 2
    constexpr unsigned DebounceTime = 0x1D2;      //!< factor * 0.5 ms
    constexpr unsigned TelegramsPer17s = 0x1D3;
    constexpr unsigned ReturnDelayFactor = 0x1D4; //!< bits 6..0
    constexpr unsigned InputParameters = 0x1D5;   //!< P0..P3 of input n at 0x1D5 + 4 * c
    constexpr unsigned FirstTimeBase = 0x1F6;
    constexpr unsigned LastTimeBase = 0x1FE;      //!< upper half: base of the delay after bus voltage return

    // Function of an input (catalogue section 2)
    constexpr unsigned FunctionDim = 2;
    constexpr unsigned FunctionDimEncoder = 4;

    // Values of section 3 for all parameter sets
    constexpr uint8_t CatalogDebounceFactor = 0x0A;
    constexpr uint8_t CatalogTelegramsPer17s = 0x1E;
    constexpr uint8_t CatalogReturnDelayFactor = 0x03;

    // Default image of the ETS product database for the EEPROM range 0x100..0x1FF (EEPROM_DATA of PROGRAM_ID 160243)
    const uint8_t defaultImage[EepromSize] =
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

    void requireValidInput(unsigned input)
    {
        REQUIRE(input >= 1);
        REQUIRE(input <= In8Inputs);
    }

    void requireValidObject(unsigned object)
    {
        REQUIRE(object < In8Objects);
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
    return difference * 100 <= nominalMs * CatalogTolerancePercent;
}

// ---------------------------------------------------------------------------------------------------------------------
// In8Config
// ---------------------------------------------------------------------------------------------------------------------

In8Config::In8Config() :
    image_(defaultImage, defaultImage + EepromSize)
{
    image_[DebounceTime - EepromStart] = CatalogDebounceFactor;
    image_[TelegramsPer17s - EepromStart] = CatalogTelegramsPer17s;
    rateLimitEnabled(false);
    image_[ReturnDelayFactor - EepromStart] = CatalogReturnDelayFactor;
    for (unsigned address = FirstTimeBase; address <= LastTimeBase; address++)
    {
        image_[address - EepromStart] = 0;
    }
    functions(0, 0, 0, 0);
}

In8Config& In8Config::functions(uint8_t byte1CE, uint8_t byte1CF, uint8_t byte1D0, uint8_t byte1D1)
{
    image_[FunctionBytes - EepromStart] = byte1CE;
    image_[FunctionBytes + 1 - EepromStart] = byte1CF;
    image_[FunctionBytes + 2 - EepromStart] = byte1D0;
    image_[FunctionBytes + 3 - EepromStart] = byte1D1;
    return *this;
}

In8Config& In8Config::input(unsigned input, uint8_t p0, uint8_t p1, uint8_t p2, uint8_t p3)
{
    requireValidInput(input);
    const unsigned first = InputParameters + 4 * (input - 1) - EepromStart;
    image_[first] = p0;
    image_[first + 1] = p1;
    image_[first + 2] = p2;
    image_[first + 3] = p3;
    return *this;
}

In8Config& In8Config::byteAt(unsigned address, uint8_t value)
{
    const bool timeBase = (address >= FirstTimeBase) && (address <= LastTimeBase);
    REQUIRE((timeBase || (address == ReturnDelayFactor)));
    image_[address - EepromStart] = value;
    return *this;
}

In8Config& In8Config::rateLimitEnabled(bool enabled)
{
    uint8_t& byte = image_[RateLimitByte - EepromStart];
    if (enabled)
    {
        byte &= static_cast<uint8_t>(~(1u << RateLimitBit));
    }
    else
    {
        byte |= static_cast<uint8_t>(1u << RateLimitBit);
    }
    return *this;
}

unsigned In8Config::functionOf(unsigned input) const
{
    const unsigned c = input - 1;
    const uint8_t byte = image_[FunctionBytes + c / 2 - EepromStart];
    if ((input & 1) != 0)
    {
        return byte & 0x0F;
    }
    return byte >> 4;
}

std::vector<uint8_t> In8Config::eepromImage() const
{
    std::vector<uint8_t> image(image_);

    // Every object has its group address of section 3; the addresses are sorted by object number already
    REQUIRE(In8Objects + 1 <= MaxAddresses);
    REQUIRE(In8Objects <= MaxAssociations);
    std::memset(&image[AddrTableCount - EepromStart], 0, AddrTableSize);
    std::memset(&image[AssocTable - EepromStart], 0, AssocTableSize);

    image[AddrTableCount - EepromStart] = static_cast<uint8_t>(In8Objects + 1);
    image[AddrTableCount - EepromStart + 1] = OwnAddress >> 8;
    image[AddrTableCount - EepromStart + 2] = OwnAddress & 0xFF;
    image[AssocTable - EepromStart] = static_cast<uint8_t>(In8Objects);
    for (unsigned object = 0; object < In8Objects; object++)
    {
        const uint16_t address = in8ObjectAddress(object);
        image[AddrTableCount - EepromStart + 3 + 2 * object] = address >> 8;
        image[AddrTableCount - EepromStart + 4 + 2 * object] = address & 0xFF;
        image[AssocTable - EepromStart + 1 + 2 * object] = static_cast<uint8_t>(object + 1); // index 0 = own address
        image[AssocTable - EepromStart + 2 + 2 * object] = static_cast<uint8_t>(object);
    }

    // The ETS sets the object types for the function of each input
    for (unsigned n = 1; n <= In8Inputs; n++)
    {
        const unsigned function = functionOf(n);
        if (function == FunctionDim)
        {
            image[ObjectTable - EepromStart + 2 + 3 * secondaryObject(n) + ObjectTypeOffset] = ObjectType4Bit;
        }
        if (function == FunctionDimEncoder)
        {
            image[ObjectTable - EepromStart + 2 + 3 * primaryObject(n) + ObjectTypeOffset] = ObjectType1Byte;
        }
    }
    return image;
}

In8Config In8Config::setA()
{
    // Catalogue section 3, set A (switching)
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
    // Catalogue section 3, set B (dimming), all time bases 0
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
    // Catalogue section 3, set C (blind), all time bases 0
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
    // Catalogue section 3, set D (dim encoder)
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
    // Catalogue section 3, set E (lock of switching)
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
    // Catalogue section 3, set F (power-up): delay 1.04 s * 3, rate limit 30 per 17 s enabled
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
    clockStart_(0)
{
    REQUIRE(bcu.userEeprom->startAddr() == EepromStart);
    for (unsigned n = 1; n <= In8Inputs; n++)
    {
        digitalWrite(inputPins[n - 1], (inputs.highMask >> (n - 1)) & 0x01);
    }

    // setup() of the application waits for the power-up delay in waitForInterrupt(), where the simulated time
    // advances (wait_hook.h); an input that changes during the delay changes in this wait
    bool changed = false;
    WaitHook change([&inputs, &changed](bool)
    {
        if ((inputs.changeInput != 0) && !changed && (millis() >= inputs.changeAtMs))
        {
            const unsigned pin = inputPins[inputs.changeInput - 1];
            digitalWrite(pin, !digitalRead(pin));
            changed = true;
        }
        return false;
    });
    if (inputs.changeInput != 0)
    {
        requireValidInput(inputs.changeInput);
    }

    startKeepingSent(config.eepromImage(), Manufacturer, DeviceType, Version);
    stampSent();
    if (telegrams == PowerUpTelegrams::Discard)
    {
        clearSent();
        resetClock();
    }
}

void In8Device::setInputPin(unsigned input, bool value)
{
    requireValidInput(input);
    digitalWrite(inputPins[input - 1], value);
    settle();
    stampSent();
}

void In8Device::setInput(unsigned input, bool value)
{
    // Debouncer::debounce() takes a value that stayed the same for the debounce time
    setInputPin(input, value);
    runFor(CatalogDebounceMs);
}

void In8Device::edgeAt(unsigned input, bool value, unsigned clockMs)
{
    REQUIRE(clockMs >= clock() + CatalogDebounceMs);
    runUntil(clockMs - CatalogDebounceMs);
    setInput(input, value);
}

void In8Device::receiveObject(unsigned object, unsigned value)
{
    requireValidObject(object);
    receiveWrite(in8ObjectAddress(object), value);
    stampSent();
}

void In8Device::runFor(unsigned milliseconds)
{
    for (unsigned i = 0; i < milliseconds; i++)
    {
        advanceTime(1);
        stampSent();
    }
}

void In8Device::runUntil(unsigned clockMs)
{
    REQUIRE(clockMs >= clock());
    runFor(clockMs - clock());
}

void In8Device::resetClock()
{
    clockStart_ = millis();
}

unsigned In8Device::clock() const
{
    return millis() - clockStart_;
}

std::vector<unsigned> In8Device::sentOn(unsigned object) const
{
    requireValidObject(object);
    return sentValues(in8ObjectAddress(object), APCI_GROUP_VALUE_WRITE_PDU);
}

std::vector<unsigned> In8Device::sentTimesOn(unsigned object) const
{
    requireValidObject(object);
    const std::vector<SentTelegram>& sent = sentTelegrams();
    REQUIRE(sentTimes_.size() == sent.size());
    std::vector<unsigned> times;
    for (size_t i = 0; i < sent.size(); i++)
    {
        if ((sent[i].destination == in8ObjectAddress(object)) && (sent[i].apci == APCI_GROUP_VALUE_WRITE_PDU))
        {
            times.push_back(sentTimes_[i] - clockStart_);
        }
    }
    return times;
}

size_t In8Device::sentCountOn(unsigned firstObject, unsigned lastObject) const
{
    requireValidObject(firstObject);
    requireValidObject(lastObject);
    size_t count = 0;
    for (unsigned object = firstObject; object <= lastObject; object++)
    {
        count += sentCount(in8ObjectAddress(object), APCI_GROUP_VALUE_WRITE_PDU);
    }
    return count;
}

unsigned In8Device::firstSentTime() const
{
    REQUIRE(!sentTimes_.empty());
    REQUIRE(sentTimes_.size() == sentTelegrams().size());
    return sentTimes_[0] - clockStart_;
}

void In8Device::clearSent()
{
    ScenarioDevice::clearSent();
    sentTimes_.clear();
}

void In8Device::stampSent()
{
    // Every telegram sent since the last call was sent at the current system time
    const size_t count = sentTelegrams().size();
    while (sentTimes_.size() < count)
    {
        sentTimes_.push_back(millis());
    }
}
