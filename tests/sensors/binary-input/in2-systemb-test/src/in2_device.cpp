/*
 *  in2_device.cpp - The in2-systemb device on the host: download, inputs, time and the telegrams it sends.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"

#include "config.h"

#include <sblib/digital_pin.h>
#include <sblib/eibSYSTEMB.h>

#include <algorithm>
#include <iterator>

#include <catch.hpp> // If possible, include catch.hpp as last header

extern SYSTEMB bcu;
extern void loop_noapp();

namespace
{
    /// The interface object 4 holds the parameters, its table is the fourth (KNX 03_05_03 3.9.3.3)
    constexpr uint32_t PARAMETER_TABLE = 3;
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    /// The application starts within this time after the start-up delay
    constexpr unsigned START_MARGIN_MS = 2;
    /// A change that lasts the debounce time and this margin is surely accepted
    constexpr unsigned DEBOUNCE_MARGIN_MS = 4;

    /// The pins of the host emulation the contacts of the channels are connected to, as the tests expect them
    constexpr int CONTACT_PINS[] = {PIO2_3, PIO2_2, PIO2_4, PIO2_5, PIO2_7, PIO2_8};
    static_assert(std::size(CONTACT_PINS) >= CHANNELS, "a pin of the host emulation for every channel");
} // namespace

std::vector<GroupObjectSetup> logicObjects(const uint8_t logic, const uint8_t outputType)
{
    return {groupObject(logicObject(logic, OBJECT_LOGIC_EXTERNAL_A), FLAGS_WRITE_COMM_TRANS_UPDATE),
            groupObject(logicObject(logic, OBJECT_LOGIC_EXTERNAL_B), FLAGS_WRITE_COMM_TRANS_UPDATE),
            groupObject(logicObject(logic, OBJECT_LOGIC_OUTPUT), FLAGS_READ_COMM_TRANS, outputType)};
}

std::vector<GroupObjectSetup> singleDimmingObjects()
{
    std::vector<GroupObjectSetup> objects;
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        objects.push_back(groupObject(channelObject(channel, OBJECT_SWITCH), FLAGS_COMM_TRANS));
        objects.push_back(groupObject(channelObject(channel, OBJECT_DIM_COMMAND), FLAGS_COMM_TRANS, BIT_4));
        const uint16_t status = channelObject(channel, OBJECT_DIM_STATUS);
        const uint16_t value = channelObject(channel, OBJECT_DIM_VALUE);
        objects.push_back(groupObject(status, FLAGS_WRITE_COMM_TRANS_UPDATE));
        objects.push_back(groupObject(value, FLAGS_WRITE_COMM_TRANS_UPDATE, BYTE_1));
        objects.push_back(groupObject(channelObject(channel, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
    }
    return objects;
}

std::vector<GroupObjectSetup> pairDimmingObjects()
{
    return {groupObject(OBJECT_SWITCH, FLAGS_COMM_TRANS), groupObject(OBJECT_DIM_COMMAND, FLAGS_COMM_TRANS, BIT_4),
            groupObject(OBJECT_LOCK, FLAGS_WRITE_COMM_TRANS_UPDATE)};
}

std::vector<GroupObjectSetup> singleBlindObjects(const bool withGroupControl)
{
    std::vector<GroupObjectSetup> objects;
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        objects.push_back(groupObject(channelObject(channel, OBJECT_BLIND_MOVE), FLAGS_COMM_TRANS));
        objects.push_back(groupObject(channelObject(channel, OBJECT_BLIND_STEP), FLAGS_COMM_TRANS));
        objects.push_back(groupObject(channelObject(channel, OBJECT_BLIND_STATUS), FLAGS_WRITE_COMM_TRANS_UPDATE));
        if (withGroupControl)
        {
            objects.push_back(groupObject(channelObject(channel, OBJECT_BLIND_GROUP_MOVE), FLAGS_COMM_TRANS));
            objects.push_back(groupObject(channelObject(channel, OBJECT_BLIND_GROUP_STEP), FLAGS_COMM_TRANS));
        }
        objects.push_back(groupObject(channelObject(channel, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
    }
    return objects;
}

std::vector<GroupObjectSetup> pairBlindObjects(const bool withGroupControl)
{
    std::vector<GroupObjectSetup> objects = {groupObject(OBJECT_BLIND_MOVE, FLAGS_COMM_TRANS),
                                             groupObject(OBJECT_BLIND_STEP, FLAGS_COMM_TRANS)};
    if (withGroupControl)
    {
        objects.push_back(groupObject(OBJECT_BLIND_GROUP_MOVE, FLAGS_COMM_TRANS));
        objects.push_back(groupObject(OBJECT_BLIND_GROUP_STEP, FLAGS_COMM_TRANS));
    }
    objects.push_back(groupObject(OBJECT_LOCK, FLAGS_WRITE_COMM_TRANS_UPDATE));
    return objects;
}

In2Device::In2Device() :
    ScenarioDevice(&bcu)
{
    // The emulated pins read low after the reset of the hardware: all contacts are open
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        setContact(channel, false);
    }
}

void In2Device::download(const ParameterImage& image, const std::vector<GroupObjectSetup>& objects)
{
    downloadLikeEts(bcu, makeEtsApplication(image, objects));
}

void In2Device::unload(const uint8_t object)
{
    REQUIRE(static_cast<UserEepromSYSTEMB*>(bcu.userEeprom)->store().setLoadState(object, LS_UNLOADED));
}

std::vector<uint8_t> In2Device::userEepromContent()
{
    const uint8_t* mirror = bcu.userEeprom->mirror();
    return std::vector<uint8_t>(mirror, mirror + bcu.userEeprom->size());
}

void In2Device::powerUp()
{
    start(userEepromContent(), MANUFACTURER_ID, APPLICATION_NUMBER, APPLICATION_VERSION);
}

void In2Device::startUp()
{
    powerUp();
    advance(DEFAULT_STARTUP_DELAY_S * MILLISECONDS_PER_SECOND + START_MARGIN_MS);
    clearSent();
}

void In2Device::powerUpKeepingSent()
{
    startKeepingSent(userEepromContent(), MANUFACTURER_ID, APPLICATION_NUMBER, APPLICATION_VERSION);
}

void In2Device::setContact(const uint8_t channel, const bool closed)
{
    digitalWrite(CONTACT_PINS[channel], !closed); // the contact connects the pin to GND
}

void In2Device::holdKey(const uint8_t channel, const unsigned heldMs)
{
    setContact(channel, true);
    advance(heldMs);
    setContact(channel, false);
    advance(DEFAULT_DEBOUNCE_TIME_MS + DEBOUNCE_MARGIN_MS);
}

void In2Device::moveContact(const uint8_t channel, const bool closed)
{
    setContact(channel, closed);
    advance(DEFAULT_DEBOUNCE_TIME_MS + DEBOUNCE_MARGIN_MS);
}

std::vector<unsigned> In2Device::written(const uint16_t objectNumber) const
{
    return sentValues(objectAddress(objectNumber), APCI_GROUP_VALUE_WRITE_PDU);
}

std::vector<std::vector<uint8_t>> In2Device::writtenData(const uint16_t objectNumber) const
{
    std::vector<std::vector<uint8_t>> telegrams;
    for (const SentTelegram& telegram: sentTelegrams())
    {
        if ((telegram.destination == objectAddress(objectNumber)) && (telegram.apci == APCI_GROUP_VALUE_WRITE_PDU))
        {
            telegrams.push_back(telegram.data);
        }
    }
    return telegrams;
}

void In2Device::changeParameter(const uint32_t offset, const uint8_t value)
{
    const auto& store = static_cast<UserEepromSYSTEMB*>(bcu.userEeprom)->store();
    REQUIRE(bcu.userEeprom->setUInt8(store.tableAddr(PARAMETER_TABLE) + offset, value));
}

void In2Device::stopApplication()
{
    loop_noapp();
}

void In2Device::advance(const unsigned milliseconds, const unsigned stepMs)
{
    unsigned passed = 0;
    while (passed < milliseconds)
    {
        const unsigned step = std::min(stepMs, milliseconds - passed);
        advanceTime(step);
        passed += step;
    }
}
