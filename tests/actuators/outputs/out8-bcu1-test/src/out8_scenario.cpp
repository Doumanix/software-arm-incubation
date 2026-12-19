/*
 *  out8_scenario.cpp - Small scenario cases of the out8: EEPROM image with named parameters, steps and contacts
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8_scenario.h"
#include "app_out8.h"
#include "catch.hpp"
#include <sblib/digital_pin.h>
#include <sblib/eib/types.h>

namespace
{
    constexpr unsigned EepromStart = 0x100;
    constexpr unsigned EepromSize = 0x100;
    constexpr unsigned OutputCount = 8;
    constexpr unsigned AdditionalFunctionCount = 4;

    // Tables of the BCU1 user EEPROM (userEepromBCU1.h), at the places of the default image of application 206001
    constexpr unsigned AssocTabPtr = 0x111; //!< low byte of the address of the association table
    constexpr unsigned CommsTabPtr = 0x112; //!< low byte of the address of the communication object table
    constexpr unsigned AddrTable = 0x116;   //!< number of addresses incl. the own address, then the addresses
    constexpr unsigned AssocTable = 0x159;  //!< number of associations, then the associations
    constexpr unsigned ObjectTable = 0x19A; //!< number of objects, RAM flags pointer, then the objects
    constexpr unsigned AddressSize = 2;     //!< high byte, low byte
    constexpr unsigned AssociationSize = 2; //!< index in the address table, object number
    constexpr unsigned ObjectSize = 3;      //!< RAM address of the value, configuration, type
    constexpr unsigned OwnAddressEntry = AddrTable + 1;
    constexpr unsigned FirstGroupAddressEntry = OwnAddressEntry + AddressSize;
    constexpr unsigned FirstAssociationEntry = AssocTable + 1;
    constexpr unsigned ObjectRamFlags = ObjectTable + 1;
    constexpr unsigned FirstObjectEntry = ObjectRamFlags + 1;
    constexpr unsigned ObjectValuePtrOffset = 0;
    constexpr unsigned ObjectConfigOffset = 1;
    constexpr unsigned ObjectTypeOffset = 2;

    constexpr uint16_t OwnAddress = 0x1101; //!< 1.1.1
    constexpr unsigned ObjectCount = 20;    //!< 8 switching, 4 additional, 8 feedback objects (pp. 297, 298)
    constexpr unsigned FirstAdditionalObject = 8;
    constexpr unsigned FirstFeedbackObject = 12;
    constexpr uint8_t RamFlags = 0xD6;         //!< RAM address of the communication flags
    constexpr uint8_t FirstObjectValue = 0x54; //!< RAM address of the value of object 0, one byte per object

    // Flags of the objects (pp. 297, 298): switching and additional objects K, S; feedback objects K, Ü
    constexpr uint8_t SwitchingConfig = COMCONF_UPDATE | COMCONF_WRITE_COMM | COMCONF_PRIO_LOW;
    constexpr uint8_t FeedbackConfig = COMCONF_UPDATE | COMCONF_TRANS_COMM | COMCONF_PRIO_LOW;

    constexpr unsigned BitsPerAdditionalFunction = 2;
    constexpr unsigned BitsPerOutputAssignment = 4;
    constexpr unsigned BitsPerBusVoltageReturn = 2;
    constexpr unsigned OutputsPerRestoreByte = 4;
} // namespace

Out8Parameters::Out8Parameters() :
    image(EepromSize, 0)
{
    at(AssocTabPtr) = AssocTable & 0xFF;
    at(CommsTabPtr) = ObjectTable & 0xFF;

    at(AddrTable) = ObjectCount + 1;
    at(OwnAddressEntry) = OwnAddress >> 8;
    at(OwnAddressEntry + 1) = OwnAddress & 0xFF;
    at(AssocTable) = ObjectCount;
    at(ObjectTable) = ObjectCount;
    at(ObjectRamFlags) = RamFlags;
    for (unsigned object = 0; object < ObjectCount; object++)
    {
        // Group address 1/0/(n + 1) of object n at index n + 1 of the address table, behind the own address
        const unsigned addressEntry = FirstGroupAddressEntry + AddressSize * object;
        const uint16_t address = groupAddress(1, 0, object + 1);
        at(addressEntry) = address >> 8;
        at(addressEntry + 1) = address & 0xFF;

        const unsigned associationEntry = FirstAssociationEntry + AssociationSize * object;
        at(associationEntry) = object + 1;
        at(associationEntry + 1) = object;

        uint8_t config = SwitchingConfig;
        if (object >= FirstFeedbackObject)
        {
            config = FeedbackConfig;
        }
        // The type of an additional object follows its function, see additionalFunction()
        const unsigned objectEntry = FirstObjectEntry + ObjectSize * object;
        at(objectEntry + ObjectValuePtrOffset) = FirstObjectValue + object;
        at(objectEntry + ObjectConfigOffset) = config;
        at(objectEntry + ObjectTypeOffset) = BIT_1;
    }
}

uint8_t& Out8Parameters::at(const unsigned address)
{
    return image[address - EepromStart];
}

void Out8Parameters::setBits(const unsigned address, const unsigned shift, const unsigned width, const unsigned value)
{
    const unsigned mask = ((1u << width) - 1) << shift;
    uint8_t& byte = at(address);
    byte = static_cast<uint8_t>((byte & ~mask) | ((value << shift) & mask));
}

Out8Parameters& Out8Parameters::switchOnDelay(const unsigned output, const uint8_t factor)
{
    REQUIRE(((output >= 1) && (output <= OutputCount)));
    at(APP_DELAY_FACTOR_ON + output - 1) = factor;
    return *this;
}

Out8Parameters& Out8Parameters::timedFunction(const unsigned output, const uint8_t onDelayFactor,
                                              const uint8_t durationFactor, const OffTelegramReaction offTelegram)
{
    REQUIRE(((output >= 1) && (output <= OutputCount)));
    setBits(APP_DELAY_ACTIVE, output - 1, 1, 1);
    setBits(APP_DELAY_ACTION, output - 1, 1, static_cast<unsigned>(offTelegram));
    at(APP_DELAY_FACTOR_ON + output - 1) = onDelayFactor;
    // Own reading of p. 298: the timed function has no time parameter of its own, its duration is the
    // switch-off delay (factor x base); the switch-on delay is the optional delay in front of it.
    at(APP_DELAY_FACTOR_OFF + output - 1) = durationFactor;
    return *this;
}

Out8Parameters& Out8Parameters::additionalFunction(const unsigned number, const unsigned output,
                                                   const AdditionalFunction function, const LogicFunction logic)
{
    REQUIRE(((number >= 1) && (number <= AdditionalFunctionCount)));
    REQUIRE(((output >= 1) && (output <= OutputCount)));
    const unsigned index = number - 1;
    // Two functions per byte, the output 1..8 in the low nibble for the first one
    setBits(APP_SPECIAL_FUNC_OBJ_1_2 + index / 2, BitsPerOutputAssignment * (index % 2), BitsPerOutputAssignment,
            output);
    setBits(APP_SPECIAL_FUNC_MODE, BitsPerAdditionalFunction * index, BitsPerAdditionalFunction,
            static_cast<unsigned>(function));
    setBits(APP_SPECIAL_LOGIC_MODE, BitsPerAdditionalFunction * index, BitsPerAdditionalFunction,
            static_cast<unsigned>(logic));
    // As in the product database: the object of a forced positioning has 2 bits, a logic or lock object 1 bit
    uint8_t type = BIT_1;
    if (function == AdditionalFunction::ForcedPositioning)
    {
        type = BIT_2;
    }
    at(FirstObjectEntry + ObjectSize * (FirstAdditionalObject + index) + ObjectTypeOffset) = type;
    return *this;
}

Out8Parameters& Out8Parameters::opener(const unsigned output)
{
    REQUIRE(((output >= 1) && (output <= OutputCount)));
    setBits(APP_CLOSER_MODE, output - 1, 1, 1);
    return *this;
}

Out8Parameters& Out8Parameters::afterBusVoltageReturn(const unsigned output, const BusVoltageReturn reaction)
{
    REQUIRE(((output >= 1) && (output <= OutputCount)));
    const unsigned index = output - 1;
    setBits(APP_RESTORE_AFTER_PL_LO + index / OutputsPerRestoreByte,
            BitsPerBusVoltageReturn * (index % OutputsPerRestoreByte), BitsPerBusVoltageReturn,
            static_cast<unsigned>(reaction));
    return *this;
}

Out8Parameters& Out8Parameters::switchingObjectTransmits(const unsigned output)
{
    REQUIRE(((output >= 1) && (output <= OutputCount)));
    const unsigned object = output - 1;
    at(FirstObjectEntry + ObjectSize * object + ObjectConfigOffset) = SwitchingConfig | COMCONF_TRANS;
    return *this;
}

Out8Parameters& Out8Parameters::invertedFeedback(const unsigned output)
{
    REQUIRE(((output >= 1) && (output <= OutputCount)));
    setBits(APP_REPORT_BACK_INVERT, output - 1, 1, 1);
    return *this;
}

std::vector<uint8_t> Out8Parameters::eepromImage() const
{
    return image;
}

Out8Scenario::Out8Scenario() :
    ScenarioDevice(&bcu)
{}

void Out8Scenario::start(const Out8Parameters& parameters)
{
    ScenarioDevice::start(parameters.eepromImage(), MANUFACTURER, DEVICETYPE, APPVERSION);
}

void Out8Scenario::startKeepingSent(const Out8Parameters& parameters)
{
    ScenarioDevice::startKeepingSent(parameters.eepromImage(), MANUFACTURER, DEVICETYPE, APPVERSION);
}

void Out8Scenario::receiveSwitching(const unsigned output, const unsigned value)
{
    REQUIRE(((output >= 1) && (output <= OutputCount)));
    receiveWrite(switchingAddress(output), value);
}

void Out8Scenario::receiveAdditional(const unsigned number, const unsigned value)
{
    REQUIRE(((number >= 1) && (number <= AdditionalFunctionCount)));
    receiveWrite(additionalAddress(number), value);
}

bool Out8Scenario::contactClosed(const unsigned output) const
{
    REQUIRE(((output >= 1) && (output <= OutputCount)));
    return digitalRead(outputPins[output - 1]) != 0;
}

std::vector<unsigned> Out8Scenario::sentFeedback(const unsigned output) const
{
    REQUIRE(((output >= 1) && (output <= OutputCount)));
    // Object n has the group address 1/0/(n + 1), see the constructor of Out8Parameters
    const unsigned object = FirstFeedbackObject + output - 1;
    return sentValues(groupAddress(1, 0, object + 1), APCI_GROUP_VALUE_WRITE_PDU);
}

void Out8Scenario::checkFeedbackSentOnce(const unsigned values) const
{
    for (unsigned output = 1; output <= OutputCount; output++)
    {
        INFO("feedback " << output);
        const std::vector<unsigned> expected = {(values >> (output - 1)) & 1u};
        CHECK(sentFeedback(output) == expected);
    }
}
