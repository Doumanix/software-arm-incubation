/*
 *  in2_device.cpp - The in2-systemb device on the host: download, inputs, time and the telegrams it sends.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"

#include "config.h"
#include "wait_hook.h"

#include <sblib/digital_pin.h>
#include <sblib/eibSYSTEMB.h>
#include <sblib/internal/iap.h>
#include <sblib/main.h>


#include <algorithm>
#include <iterator>

#include <catch.hpp> // If possible, include catch.hpp as last header

extern SYSTEMB bcu;
extern void loop_noapp();
extern unsigned int wfiSystemTimeInc;
extern void setMillis(unsigned int newSystemTime);

namespace
{
    /// The interface object 4 holds the parameters, its table is the fourth (KNX 03_05_03 3.9.3.3)
    constexpr uint32_t PARAMETER_TABLE = 3;
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    /// The application starts within this time after the start-up delay
    constexpr unsigned START_MARGIN_MS = 2;
    /// A change that lasts the debounce time and this margin is surely accepted
    constexpr unsigned DEBOUNCE_MARGIN_MS = 4;

    // A T_CONNECT frame from a device to the own address: control field, source 1.1.20, hop count 6, TPCI
    // (KNX 03_03_03)
    constexpr uint8_t CONTROL_SYSTEM_PRIORITY = 0xB0;
    constexpr uint8_t SOURCE_HIGH = 0x11;
    constexpr uint8_t SOURCE_LOW = 0x14;
    constexpr uint8_t HOP_COUNT_6_NO_DATA = 0x60;
    constexpr uint8_t TPCI_CONNECT = 0x80;
    constexpr uint8_t CONNECT_FRAME_LENGTH = 8;
    constexpr uint8_t CHECKSUM_START = 0xFF;

    constexpr uint32_t PULL_UP_MODE_MASK = 0x18; //!< the MODE field of the IOCON register of a pin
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

bool In2Device::pinIsOutput(const uint8_t channel) const
{
    const int pin = CONTACT_PINS[channel];
    return (gpioPorts[digitalPinToPort(pin)]->DIR & digitalPinToBitMask(pin)) != 0;
}

bool In2Device::pinHasPullUp(const uint8_t channel) const
{
    const uint32_t iocon = *ioconPointer(static_cast<PortPin>(CONTACT_PINS[channel]));
    return (iocon & PULL_UP_MODE_MASK) == PULL_UP;
}

bool In2Device::pinHigh(const uint8_t channel) const
{
    return digitalRead(CONTACT_PINS[channel]);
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
        letBusRest();
        advanceTime(step);
        passed += step;
    }
}

void In2Device::letBusRest()
{
    if (!busPaused && !bcu.bus->idle())
    {
        startBus();
    }
}

void In2Device::restart()
{
    // The steps of ScenarioDevice::startKeepingSent() without the new flash: the counts stay in it
    bcuUnderTest = &bcu;
    busPaused = false;
    const std::vector<uint8_t> image = userEepromContent();
    for (size_t index = 0; index < image.size(); index++)
    {
        (*bcu.userEeprom)[bcu.userEeprom->startAddr() + index] = image[index];
    }
    memcpy(FLASH_BASE_ADDRESS + iapFlashSize() - FLASH_SECTOR_SIZE, bcu.userEeprom->mirror(), image.size());
    bcu.begin(MANUFACTURER_ID, APPLICATION_NUMBER, APPLICATION_VERSION);
    startBus();

    setMillis(0);
    wfiSystemTimeInc = 1; // delay() of the application start needs a running time
    setup();
    wfiSystemTimeInc = 0;
    startBus();
    settle();
}

void In2Device::restartFirmware()
{
    // The emulated bus has no timer interrupt. While Bus::end() waits for one after the flush has resumed the bus, the
    // hook gives it that interrupt, as startBus() does after setup().
    const WaitHook busInterrupt(
            [this](const bool)
            {
                startBus();
                return false;
            });
    bcu.softSystemReset(); // the reset itself is not emulated
    restart();
}

void In2Device::pauseBus()
{
    bcu.bus->pause();
    busPaused = true;
}

bool In2Device::busIdle() const
{
    return bcu.bus->idle();
}

void In2Device::openConnection()
{
    const uint16_t own = bcu.ownAddress();
    const uint8_t frame[CONNECT_FRAME_LENGTH - 1] = {
            CONTROL_SYSTEM_PRIORITY, SOURCE_HIGH,         SOURCE_LOW,  highOctet(own),
            lowOctet(own),           HOP_COUNT_6_NO_DATA, TPCI_CONNECT};
    uint8_t checksum = CHECKSUM_START;
    for (const uint8_t octet: frame)
    {
        checksum ^= octet;
    }
    uint8_t* telegram = bcu.bus->telegram;
    std::copy(std::begin(frame), std::end(frame), telegram);
    telegram[CONNECT_FRAME_LENGTH - 1] = checksum;
    bcu.bus->telegramLen = CONNECT_FRAME_LENGTH;
    bcu.processTelegram(telegram, CONNECT_FRAME_LENGTH);
    settle();
}
