/*
 *  out8_device.cpp - Readable test steps for the out8 scenario catalogue
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8_device.h"
#include "app_out8.h"
#include "catch.hpp"
#include <algorithm>
#include <cstring>
#include <exception>

extern unsigned int wfiSystemTimeInc;

namespace
{
    constexpr unsigned eepromStart = 0x100;
    constexpr unsigned eepromSize = 0x100;

    // Layout of the default image of the ETS product database (ets2.vd_, SHA-256
    // C6EE38BC956F25D36E98E62CF0A46D1F1658C05FC5073906086A8A6AAC0C20BD), program "Schalten RM, VK, ZF 206001":
    constexpr unsigned addrTableCount = 0x116; //!< number of addresses incl. the own address, then 2 bytes per address
    constexpr unsigned assocTable = 0x159;     //!< number of associations, then (address index, object) pairs
    constexpr unsigned objectTable = 0x19A;    //!< number of objects, RAM pointer, then 3 bytes per object
    constexpr unsigned objectTypeOffset = 2;   //!< type byte inside the 3 bytes of an object

    // Communication objects of the application, see the associations in Out8Config::eepromImage()
    constexpr unsigned firstSwitchingObject = 0;
    constexpr unsigned firstAdditionalObject = 8;
    constexpr unsigned firstFeedbackObject = 12;

    constexpr uint16_t ownAddress = 0x1101;
    constexpr unsigned maxAddresses = 23;
    constexpr unsigned maxAssociations = 29;

    // Parameter locations of the catalogue, section 2
    constexpr unsigned additionalOutput = 0x1D8;
    constexpr unsigned onDelayFactor = 0x1DA;
    constexpr unsigned offDelayFactor = 0x1E2;
    constexpr unsigned timedFunctionBits = 0x1EA;
    constexpr unsigned ignoreOffBits = 0x1EB;
    constexpr unsigned additionalFunction = 0x1ED;
    constexpr unsigned logicKind = 0x1EE;
    constexpr unsigned lockActions = 0x1EF;
    constexpr unsigned lockPolarity = 0x1F1;
    constexpr unsigned openerBits = 0x1F2;
    constexpr unsigned feedbackInvertBits = 0x1F3;
    constexpr unsigned failureReaction = 0x1F4;
    constexpr unsigned returnReaction = 0x1F6;
    constexpr unsigned timeBase = 0x1F9;
    constexpr unsigned AdditionalObjectCount = 4;
    constexpr unsigned AdditionalFunctionWidth = 2; //!< bits per additional object at additionalFunction
    constexpr unsigned AdditionalFunctionMask = 0x03;
    constexpr unsigned LockPolarityMask = 0x01; //!< one bit per additional object at lockPolarity

    // Reaction after bus voltage return the ETS downloads for every output: 1 (open) in each 2 bit field, read back as
    // 1F6=55 1F7=55 from all four devices (images/set*.eep.txt), the default image above holds 0 (last value) there
    constexpr uint8_t etsReturnReaction = 0x55;

    // Default image of the ETS product database for the EEPROM range 0x100..0x1FF
    const uint8_t defaultImage[eepromSize] =
    {
        0xff, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x00, 0x00, 0xfe, 0x11, 0x40, 0x00, 0x00, 0xff, 0xe0, 0x63,
        0xa7, 0x59, 0x9a, 0x00, 0x00, 0x00, 0x15, 0xff, 0xff, 0x00, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00,
        0x04, 0x00, 0x05, 0x00, 0x06, 0x00, 0x07, 0x00, 0x08, 0x00, 0x09, 0x00, 0x0a, 0x00, 0x0b, 0x00,
        0x0c, 0x00, 0x0d, 0x00, 0x0e, 0x00, 0x0f, 0x00, 0x10, 0x00, 0x11, 0x00, 0x12, 0x00, 0x13, 0x00,
        0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0x01, 0x00, 0x02, 0x01, 0x03, 0x02,
        0x04, 0x03, 0x05, 0x04, 0x06, 0x05, 0x07, 0x06, 0x08, 0x07, 0x09, 0x08, 0x0a, 0x09, 0x0b, 0x0a,
        0x0c, 0x0b, 0x0d, 0x0c, 0x0e, 0x0d, 0x0f, 0x0e, 0x10, 0x0f, 0x11, 0x10, 0x12, 0x11, 0x13, 0x12,
        0x14, 0x13, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0xd6, 0x54, 0x97, 0x00, 0x55,
        0x97, 0x00, 0x56, 0x97, 0x00, 0x57, 0x97, 0x00, 0x58, 0x97, 0x00, 0x59, 0x97, 0x00, 0x5a, 0x97,
        0x00, 0x5b, 0x97, 0x00, 0x5c, 0x97, 0x01, 0x5d, 0x97, 0x01, 0x5e, 0x97, 0x01, 0x5f, 0x97, 0x01,
        0x60, 0xc7, 0x00, 0x61, 0xc7, 0x00, 0x62, 0xc7, 0x00, 0x63, 0xc7, 0x00, 0x64, 0xc7, 0x00, 0x65,
        0xc7, 0x00, 0x66, 0xc7, 0x00, 0x67, 0xc7, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xcd, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    };

    void requireValidOutput(unsigned output)
    {
        REQUIRE(output >= 1);
        REQUIRE(output <= 8);
    }

    void requireValidObject(unsigned object)
    {
        REQUIRE(object >= 1);
        REQUIRE(object <= 4);
    }
} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Out8Config
// ---------------------------------------------------------------------------------------------------------------------

Out8Config::Out8Config() :
    image_(defaultImage, defaultImage + eepromSize),
    central_(false)
{
    image_[returnReaction - eepromStart] = etsReturnReaction;
    image_[returnReaction + 1 - eepromStart] = etsReturnReaction;
    for (unsigned i = 0; i < 8; i++)
    {
        feedbackPresent_[i] = true;
    }
    for (unsigned i = 0; i < 4; i++)
    {
        forced_[i] = false;
    }
}

void Out8Config::setBit(unsigned address, unsigned bit, bool value)
{
    uint8_t& byte = image_[address - eepromStart];
    if (value)
    {
        byte |= static_cast<uint8_t>(1u << bit);
    }
    else
    {
        byte &= static_cast<uint8_t>(~(1u << bit));
    }
}

void Out8Config::setField(unsigned address, unsigned shift, unsigned mask, unsigned value)
{
    uint8_t& byte = image_[address - eepromStart];
    byte = static_cast<uint8_t>((byte & ~(mask << shift)) | ((value & mask) << shift));
}

void Out8Config::setTimeBase(unsigned output, unsigned base)
{
    const unsigned o = output - 1;
    unsigned shift;
    if ((o & 1) != 0)
    {
        shift = 0;
    }
    else
    {
        shift = 4;
    }
    setField(timeBase + ((o + 1) >> 1), shift, 0x0F, base);
}

Out8Config& Out8Config::opener(unsigned output)
{
    requireValidOutput(output);
    setBit(openerBits, output - 1, true);
    return *this;
}

Out8Config& Out8Config::feedbackInverted(unsigned output)
{
    requireValidOutput(output);
    setBit(feedbackInvertBits, output - 1, true);
    return *this;
}

Out8Config& Out8Config::noFeedback(unsigned output)
{
    requireValidOutput(output);
    feedbackPresent_[output - 1] = false;
    return *this;
}

Out8Config& Out8Config::alsoSwitchedBy(unsigned output, uint16_t address)
{
    requireValidOutput(output);
    extraAssociations_.push_back(std::make_pair(address, output));
    return *this;
}

Out8Config& Out8Config::centralAddressForAll()
{
    central_ = true;
    return *this;
}

Out8Config& Out8Config::onDelay(unsigned output, unsigned factor, unsigned base)
{
    requireValidOutput(output);
    const unsigned o = output - 1;
    setField(onDelayFactor + o, 0, 0x7F, factor);
    setTimeBase(output, base);
    return *this;
}

Out8Config& Out8Config::offDelay(unsigned output, unsigned factor, unsigned base)
{
    requireValidOutput(output);
    const unsigned o = output - 1;
    setField(offDelayFactor + o, 0, 0x7F, factor);
    setTimeBase(output, base);
    return *this;
}

Out8Config& Out8Config::timedFunction(unsigned output, unsigned onFactor, unsigned offFactor, bool ignoreOff)
{
    requireValidOutput(output);
    const unsigned o = output - 1;
    setBit(timedFunctionBits, o, true);
    setBit(ignoreOffBits, o, ignoreOff);
    setField(onDelayFactor + o, 0, 0x7F, onFactor);
    setField(offDelayFactor + o, 0, 0x7F, offFactor);
    setTimeBase(output, 0);
    return *this;
}

Out8Config& Out8Config::logic(unsigned object, unsigned output, LogicKind kind)
{
    requireValidObject(object);
    requireValidOutput(output);
    const unsigned j = object - 1;
    setField(additionalOutput + (j >> 1), (j & 1) * 4, 0x0F, output);
    setField(additionalFunction, j * 2, 0x03, static_cast<unsigned>(AdditionalFunction::Logic));
    setField(logicKind, j * 2, 0x03, static_cast<unsigned>(kind));
    return *this;
}

Out8Config& Out8Config::lock(unsigned object, unsigned output, LockAction atBegin, LockAction atEnd, bool lockedIsOne)
{
    requireValidObject(object);
    requireValidOutput(output);
    const unsigned j = object - 1;
    setField(additionalOutput + (j >> 1), (j & 1) * 4, 0x0F, output);
    setField(additionalFunction, j * 2, 0x03, static_cast<unsigned>(AdditionalFunction::Lock));
    setField(lockActions + (j >> 1), (j & 1) * 4, 0x03, static_cast<unsigned>(atBegin));
    setField(lockActions + (j >> 1), (j & 1) * 4 + 2, 0x03, static_cast<unsigned>(atEnd));
    setBit(lockPolarity, j, !lockedIsOne);
    return *this;
}

Out8Config& Out8Config::forcedPositioning(unsigned object, unsigned output)
{
    requireValidObject(object);
    requireValidOutput(output);
    const unsigned j = object - 1;
    setField(additionalOutput + (j >> 1), (j & 1) * 4, 0x0F, output);
    setField(additionalFunction, j * 2, 0x03, static_cast<unsigned>(AdditionalFunction::ForcedPositioning));
    forced_[j] = true;
    return *this;
}

Out8Config& Out8Config::reactionAfterReturn(unsigned output, PowerReaction reaction)
{
    requireValidOutput(output);
    const unsigned o = output - 1;
    setField(returnReaction + (o >> 2), (o & 3) * 2, 0x03, static_cast<unsigned>(reaction));
    return *this;
}

Out8Config& Out8Config::reactionOnFailure(unsigned output, PowerReaction reaction)
{
    requireValidOutput(output);
    const unsigned o = output - 1;
    setField(failureReaction + (o >> 2), (o & 3) * 2, 0x03, static_cast<unsigned>(reaction));
    return *this;
}

std::vector<uint8_t> Out8Config::eepromImage() const
{
    std::vector<uint8_t> image(image_);

    // Associations of group addresses with communication objects: 0..7 outputs, 8..11 additional, 12..19 feedback
    std::vector<std::pair<uint16_t, unsigned>> associations;
    for (unsigned n = 1; n <= 8; n++)
    {
        associations.push_back(std::make_pair(catalogueSwitchingAddress(n), n - 1));
        if (central_)
        {
            associations.push_back(std::make_pair(centralAddress(), n - 1));
        }
        if (feedbackPresent_[n - 1])
        {
            associations.push_back(std::make_pair(feedbackAddress(n), 11 + n));
        }
    }
    for (unsigned k = 1; k <= 4; k++)
    {
        associations.push_back(std::make_pair(catalogueAdditionalAddress(k), 7 + k));
    }
    for (size_t i = 0; i < extraAssociations_.size(); i++)
    {
        associations.push_back(std::make_pair(extraAssociations_[i].first, extraAssociations_[i].second - 1));
    }

    // The address table is sorted, the own address comes first
    std::vector<uint16_t> addresses;
    for (size_t i = 0; i < associations.size(); i++)
    {
        addresses.push_back(associations[i].first);
    }
    std::sort(addresses.begin(), addresses.end());
    addresses.erase(std::unique(addresses.begin(), addresses.end()), addresses.end());
    REQUIRE(addresses.size() + 1 <= maxAddresses);
    REQUIRE(associations.size() <= maxAssociations);

    // Clear the tables, the default image holds 20 placeholder addresses
    std::memset(&image[addrTableCount - eepromStart], 0, assocTable - addrTableCount);
    std::memset(&image[assocTable - eepromStart], 0, objectTable - assocTable);

    image[addrTableCount - eepromStart] = static_cast<uint8_t>(addresses.size() + 1);
    image[addrTableCount - eepromStart + 1] = ownAddress >> 8;
    image[addrTableCount - eepromStart + 2] = ownAddress & 0xFF;
    for (size_t i = 0; i < addresses.size(); i++)
    {
        image[addrTableCount - eepromStart + 3 + 2 * i] = addresses[i] >> 8;
        image[addrTableCount - eepromStart + 4 + 2 * i] = addresses[i] & 0xFF;
    }

    // Association table sorted by the index of the group address (the own address has index 0)
    std::vector<std::pair<unsigned, unsigned>> pairs;
    for (size_t i = 0; i < associations.size(); i++)
    {
        const size_t index = std::find(addresses.begin(), addresses.end(), associations[i].first) - addresses.begin();
        pairs.push_back(std::make_pair(static_cast<unsigned>(index + 1), associations[i].second));
    }
    std::sort(pairs.begin(), pairs.end());
    image[assocTable - eepromStart] = static_cast<uint8_t>(pairs.size());
    for (size_t i = 0; i < pairs.size(); i++)
    {
        image[assocTable - eepromStart + 1 + 2 * i] = static_cast<uint8_t>(pairs[i].first);
        image[assocTable - eepromStart + 2 + 2 * i] = static_cast<uint8_t>(pairs[i].second);
    }

    // The ETS makes the additional objects 2 bit objects for forced positioning and 1 bit objects otherwise
    for (unsigned j = 0; j < 4; j++)
    {
        uint8_t type = 0;
        if (forced_[j])
        {
            type = 1;
        }
        image[objectTable - eepromStart + 2 + 3 * (8 + j) + objectTypeOffset] = type;
    }
    return image;
}

Out8Config Out8Config::setA()
{
    Out8Config config;
    config.opener(2);
    config.feedbackInverted(3);
    config.noFeedback(4);
    config.alsoSwitchedBy(4, catalogueSwitchingAddress(3));
    config.centralAddressForAll();
    return config;
}

Out8Config Out8Config::setB()
{
    Out8Config config;
    config.onDelay(1, 10);
    config.offDelay(2, 10);
    config.onDelay(3, 10);
    config.offDelay(3, 20);
    config.timedFunction(4, 0, 20, false);
    config.timedFunction(5, 0, 20, true);
    config.timedFunction(6, 10, 20, false);
    config.onDelay(7, 3, 3); // base index 3 = 8 * 130 ms = 1.04 s, the nearest to the 1.0 s of the catalogue
    return config;
}

Out8Config Out8Config::setC()
{
    Out8Config config;
    config.logic(1, 1, LogicKind::Or);
    config.logic(2, 2, LogicKind::And);
    config.logic(3, 3, LogicKind::AndWithRecirculation);
    config.lock(4, 7, LockAction::SwitchOff, LockAction::SwitchOn, true);
    return config;
}

Out8Config Out8Config::setC2()
{
    Out8Config config;
    config.lock(1, 1, LockAction::SwitchOn, LockAction::SwitchOff, false);
    config.lock(2, 2, LockAction::NoChange, LockAction::NoChange, true);
    config.forcedPositioning(3, 3);
    config.forcedPositioning(4, 4);
    config.opener(4);
    return config;
}

Out8Config Out8Config::setC3()
{
    Out8Config config;
    config.forcedPositioning(1, 1);
    config.onDelay(1, 10);
    config.logic(2, 2, LogicKind::Or);
    config.onDelay(2, 10);
    config.lock(3, 3, LockAction::NoChange, LockAction::NoChange, true);
    config.offDelay(3, 10);
    return config;
}

Out8Config Out8Config::setC4()
{
    Out8Config config;
    config.opener(1);
    config.lock(1, 1, LockAction::SwitchOff, LockAction::SwitchOn, true);
    return config;
}

Out8Config Out8Config::setC5()
{
    // Logic behind a delay (catalogue section 8): OR with off delay on output 1, AND with on delay on output 2
    Out8Config config;
    config.logic(1, 1, LogicKind::Or);
    config.offDelay(1, 10);
    config.logic(2, 2, LogicKind::And);
    config.onDelay(2, 10);
    return config;
}

Out8Config Out8Config::setC6()
{
    // Timed function with logic (catalogue section 8): OR on output 1 and AND on output 2, timed function 2.6 s;
    // OR on output 3, timed function with on delay 1.3 s and duration 2.6 s; OFF switches off on all three
    Out8Config config;
    config.logic(1, 1, LogicKind::Or);
    config.timedFunction(1, 0, 20, false);
    config.logic(2, 2, LogicKind::And);
    config.timedFunction(2, 0, 20, false);
    config.logic(3, 3, LogicKind::Or);
    config.timedFunction(3, 10, 20, false);
    return config;
}

Out8Config Out8Config::setD()
{
    Out8Config config;
    config.reactionAfterReturn(1, PowerReaction::Open);
    config.reactionAfterReturn(2, PowerReaction::Close);
    config.reactionAfterReturn(3, PowerReaction::LastValue);
    config.opener(4);
    config.reactionAfterReturn(4, PowerReaction::Close);
    config.reactionOnFailure(5, PowerReaction::LastValue);
    config.reactionOnFailure(6, PowerReaction::Close);
    config.reactionOnFailure(7, PowerReaction::Open);
    config.reactionAfterReturn(8, PowerReaction::Close);
    config.onDelay(8, 10);
    return config;
}

Out8Config Out8Config::setD2()
{
    // As set D, but opener output 4 opens after bus voltage return (catalogue section 8)
    Out8Config config = setD();
    config.reactionAfterReturn(4, PowerReaction::Open);
    return config;
}

// ---------------------------------------------------------------------------------------------------------------------
// Out8Device
// ---------------------------------------------------------------------------------------------------------------------

Out8Device::Out8Device(const Out8Config& config) :
    ScenarioDevice(&bcu),
    image_(config.eepromImage())
{
    for (unsigned n = 1; n <= 8; n++)
    {
        switchingAddresses_[n - 1] = catalogueSwitchingAddress(n);
        feedbackAddresses_[n - 1] = feedbackAddress(n);
    }
    for (unsigned k = 1; k <= 4; k++)
    {
        additionalAddresses_[k - 1] = catalogueAdditionalAddress(k);
    }
    REQUIRE(bcu.userEeprom->startAddr() == eepromStart);
    start(image_, MANUFACTURER, DEVICETYPE, APPVERSION);
}

Out8Device::Out8Device(const EepromImage& etsImage) :
    ScenarioDevice(&bcu),
    image_(etsImage.bytes)
{
    REQUIRE(etsImage.startAddress == eepromStart);
    REQUIRE(image_.size() == eepromSize);
    for (unsigned n = 1; n <= 8; n++)
    {
        switchingAddresses_[n - 1] = bcu1GroupAddressOfObject(etsImage, firstSwitchingObject + n - 1);
        feedbackAddresses_[n - 1] = bcu1GroupAddressOfObject(etsImage, firstFeedbackObject + n - 1);
    }
    for (unsigned k = 1; k <= 4; k++)
    {
        additionalAddresses_[k - 1] = bcu1GroupAddressOfObject(etsImage, firstAdditionalObject + k - 1);
    }
    REQUIRE(bcu.userEeprom->startAddr() == eepromStart);
    start(image_, MANUFACTURER, DEVICETYPE, APPVERSION);
}

Out8Device::~Out8Device()
{
    // A lock outlives the case and the fixture of the next case checks that none is left (fixture.cpp), so release
    // every lock object through its telegram: the lock ends when the object value equals its polarity bit
    // (handleBlockingLogic() in app_out8.cpp). A failed step ends the case with an exception, then nothing is sent.
    if (std::uncaught_exceptions() > 0)
    {
        return;
    }
    for (unsigned k = 1; k <= AdditionalObjectCount; k++)
    {
        const unsigned shift = (k - 1) * AdditionalFunctionWidth;
        const unsigned function = (image_[additionalFunction - eepromStart] >> shift) & AdditionalFunctionMask;
        if (function != static_cast<unsigned>(AdditionalFunction::Lock))
        {
            continue;
        }
        const unsigned unlocked = (image_[lockPolarity - eepromStart] >> (k - 1)) & LockPolarityMask;
        receiveAdditional(k, unlocked);
    }
}

void Out8Device::receiveSwitching(unsigned output, unsigned value)
{
    requireValidOutput(output);
    receiveWrite(switchingAddresses_[output - 1], value);
}

void Out8Device::receiveAdditional(unsigned object, unsigned value)
{
    requireValidObject(object);
    receiveWrite(additionalAddresses_[object - 1], value);
}

void Out8Device::receiveOn(uint16_t address, unsigned value)
{
    receiveWrite(address, value);
}

void Out8Device::restartAfterPowerLoss()
{
    restart();
    clearSent();
}

void Out8Device::restartAfterPowerLossKeepingSent()
{
    restart();
}

void Out8Device::restart()
{
    // As the device on a bus voltage failure and return: the relay state is kept, stopApplication() stops the
    // application (timers stopped, all coils off) and the bus, the bus is started again and the application
    // initialises with the kept state.
    const unsigned lastRelayState = getRelaysState();
    stopApplication();
    bcu.begin(MANUFACTURER, DEVICETYPE, APPVERSION);
    startBus();
    wfiSystemTimeInc = 1;
    initApplication(static_cast<int>(lastRelayState));
    wfiSystemTimeInc = 0;
    settle();
}

bool Out8Device::contactClosed(unsigned output) const
{
    requireValidOutput(output);
    return digitalRead(outputPins[output - 1]) != 0;
}

bool Out8Device::on(unsigned output) const
{
    requireValidOutput(output);
    const bool opener = (image_[openerBits - eepromStart] >> (output - 1)) & 0x01;
    return contactClosed(output) != opener;
}

unsigned Out8Device::onMask() const
{
    unsigned mask = 0;
    for (unsigned output = 1; output <= 8; output++)
    {
        if (on(output))
        {
            mask |= 1u << (output - 1);
        }
    }
    return mask;
}

std::vector<unsigned> Out8Device::sentFeedback(unsigned output) const
{
    requireValidOutput(output);
    return sentValues(feedbackAddresses_[output - 1], APCI_GROUP_VALUE_WRITE_PDU);
}

size_t Out8Device::sentResponses(uint16_t address) const
{
    return sentCount(address, APCI_GROUP_VALUE_RESPONSE_PDU);
}
