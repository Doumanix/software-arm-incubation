/*
 *  roljal_device.cpp - The rol-jal-bim112 with bus voltage monitoring (BUSFAIL) on the host: user EEPROM image, bus
 *                      voltage, ADC interrupt, probes
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "roljal_device.h"
#include "app_main.h"
#include "app-rol-jal.h"
#include "blind.h"
#include "bus_return.h"
#include "channel.h"
#include "config.h"
#include "catch.hpp"
#include <sblib/main.h>
#include <sblib/digital_pin.h>
#include <sblib/eib/bus.h>
#include <sblib/eib/propertiesBCU2.h>
#include <sblib/eib/userEepromFlash.h>
#include <sblib/internal/iap.h>
#include <cstring>
#include <new>

extern unsigned int wfiSystemTimeInc;
extern NonVolatileSetting AppNovSetting;
extern UserEepromFlash userEepromFlash;
extern Channel* channels[CHANNEL_COUNT];
extern void setMillis(unsigned int newSystemTime);

namespace
{
    // User EEPROM of the MASK0701 (UserEepromMASK0701), in the flash through UserEepromFlash
    constexpr unsigned EepromStart = 0x3F00;
    constexpr unsigned EepromSize = 3072;
    constexpr unsigned LoadStates = 0x3F70;   //!< load states of the interface objects
    constexpr unsigned AddrTabAddr = 0x3F78;  //!< address of the address table, little endian
    constexpr unsigned AssocTabAddr = 0x3F7A; //!< address of the association table, little endian
    constexpr unsigned CommsTabAddr = 0x3F7C; //!< address of the com object table, little endian

    constexpr unsigned AddrTable = 0x4000;
    constexpr unsigned AssocTable = 0x4040;
    constexpr unsigned ObjectTable = 0x4080;
    constexpr uint16_t FlagsTable = 0x06C5; //!< RAM flags of the com objects, in the user RAM
    constexpr uint16_t ObjectRam = 0x0700;  //!< values of the com objects, two bytes per object
    constexpr unsigned ObjectEntrySize = 4; //!< data pointer (high byte first), config, type

    constexpr uint16_t OwnAddress = 0x1101; //!< 1.1.1
    constexpr unsigned ChannelCount = 4;
    constexpr unsigned ObjectsPerChannel = 20;
    constexpr unsigned FirstChannelObject = 13;
    constexpr unsigned ObjectCount = FirstChannelObject + ChannelCount * ObjectsPerChannel;
    constexpr uint8_t ObjectConfig = COMCONF_COMM | COMCONF_READ | COMCONF_WRITE | COMCONF_TRANS | COMCONF_UPDATE;

    // Parameters of a channel (Channel::Channel()), from currentVersion.baseAddress
    constexpr unsigned ChannelParameters = 0x4578;
    constexpr unsigned ChannelParametersSize = 72;
    constexpr uint8_t ShutterType = 1;           //!< first byte of the parameters: 0 blind, 1 shutter
    constexpr unsigned PauseChangeDirOffset = 2; //!< ms
    constexpr unsigned OpenTimeOffset = 4;       //!< s
    constexpr unsigned MotorOnDelayOffset = 55;  //!< ms, 0 would never start the motor (Timeout::start(0) stops)
    constexpr unsigned AlarmSize = 10 + 4 * 8;   //!< header and 4 alarms of a channel
    constexpr unsigned AutomaticOffset = 0x10;   //!< behind the channels and alarms, one byte per channel
    constexpr uint8_t AutomaticOff = 0xFF;
    constexpr uint16_t PauseChangeDirMs = 100;
    constexpr uint16_t OpenTimeS = 10;
    constexpr uint8_t MotorOnDelayMs = 10;
    // Further parameters of a channel as Channel::Channel(), Shutter::Shutter() and Blind::Blind() read them
    constexpr uint8_t BLIND_TYPE = 0;              //!< first byte of the parameters: blind
    constexpr uint8_t INACTIVE_TYPE = 0xFF;        //!< first byte of the parameters: channel not active
    constexpr unsigned SHORT_TIME_OFFSET = 6;      //!< ms, short operation of a shutter, step of a blind
    constexpr unsigned SLAT_TIME_OFFSET = 8;       //!< ms
    constexpr unsigned EXTENSION_OFFSET = 58;      //!< percent of the travel time
    constexpr unsigned CLOSE_TIME_OFFSET = 62;     //!< s
    constexpr unsigned OPERATION_OFFSET = 65;      //!< options of the operation
    constexpr unsigned SHORT_OPERATION_Pos = 6;    //!< shutter: short operation on the object "step"
    constexpr uint8_t SHORT_OPERATION_Msk = 1u << SHORT_OPERATION_Pos;
    constexpr unsigned CENTRAL_OFFSET = 0x18;      //!< behind the channels and alarms, one byte per channel
    constexpr uint8_t CENTRAL_ON = 1;

    // Objects with a group address besides "move up/down" of the channels
    constexpr unsigned CENTRAL_UP_DOWN_OBJECT = 0; //!< central object "move up/down" of all channels
    constexpr unsigned CENTRAL_OBJECTS = 3;        //!< central objects with one bit: up/down, step, stop
    constexpr unsigned CHANNEL_ADDRESS_GROUPS = 3; //!< up/down, step and stop of every channel
    constexpr unsigned ADDRESS_COUNT = 1 + CHANNEL_ADDRESS_GROUPS * ChannelCount + 1; //!< own, channels, central
    constexpr unsigned ASSOCIATION_COUNT = ADDRESS_COUNT - 1;
    constexpr unsigned TABLE_COUNT_SIZE = 1;         //!< number of entries in front of the address, association table
    constexpr unsigned TABLE_ENTRY_SIZE = 2;         //!< an address, an association (address index, object)
    constexpr unsigned OBJECT_TABLE_HEADER_SIZE = 3; //!< number of objects, address of the RAM flags
    static_assert(AddrTable + TABLE_COUNT_SIZE + TABLE_ENTRY_SIZE * ADDRESS_COUNT <= AssocTable,
                  "address table overlaps");
    static_assert(AssocTable + TABLE_COUNT_SIZE + TABLE_ENTRY_SIZE * ASSOCIATION_COUNT <= ObjectTable,
                  "association table overlaps");
    static_assert(ObjectTable + OBJECT_TABLE_HEADER_SIZE + ObjectEntrySize * ObjectCount <= ChannelParameters,
                  "object table overlaps");

    constexpr uint32_t AdcDone = 0x80000000;
    // 10 bit samples, the monitor converts them to mV at the pin (3405 mV full scale) and compares them with the
    // thresholds of config.h converted by AppCallback::convertmVAD()
    constexpr uint32_t SampleHigh = 700; //!< about 2330, above the return threshold (26 V: 2029)
    constexpr uint32_t SampleLow = 300;  //!< about 998, below the failure threshold (24 V: 1950)
    constexpr unsigned SettlingSamples = 3; //!< samples until the mean of the monitor follows a new level
    constexpr unsigned MaxPasses = 100000;
    constexpr unsigned BusFailStorage = 0xEE00;    //!< flash address of the bus fail storage, as AppNovSetting
    constexpr unsigned BusFailStorageSize = 0x100; //!< its size

    BusFailProbes seen;
    bool insideInterrupt = false;
    uint32_t primask = 0;                     //!< interrupt mask of the main loop, busReturnLock()
    std::vector<std::function<void()>> held; //!< ADC interrupts held back by the mask
    bool insideBegin = false;
    std::function<void()> actions[static_cast<unsigned>(StartPoint::Count)];

    void feed(const uint32_t sample)
    {
        _LPC_ADC.DR[busVoltageMonitor.getADChannel()] = AdcDone | (sample << 6);
        busVoltageMonitor.adcInterruptHandler();
    }

    /** The ADC interrupt runs the handler at once, unless it runs already or the interrupts are masked. */
    void adcInterrupt(const std::function<void()>& handler)
    {
        if (insideInterrupt)
        {
            return; // the ADC interrupt does not interrupt itself, the sample is lost
        }
        if (primask != 0)
        {
            seen.interruptsHeld++;
            held.push_back(handler);
            return;
        }
        insideInterrupt = true;
        handler();
        insideInterrupt = false;
    }
} // namespace

RolJalTestFixture::RolJalTestFixture()
{
    // HostTestFixture has reset the emulated hardware and the system time. setup() of the case creates the channels
    // again.
    resetGlobalBcu(&bcu);
}

RolJalParameters::RolJalParameters() :
    image(EepromSize, 0)
{
    at(LoadStates + OT_ADDR_TABLE) = LS_LOADED;
    at(LoadStates + OT_ASSOC_TABLE) = LS_LOADED;
    at(LoadStates + OT_APPLICATION) = LS_LOADED;
    at(AddrTabAddr) = AddrTable & 0xFF;
    at(AddrTabAddr + 1) = AddrTable >> 8;
    at(AssocTabAddr) = AssocTable & 0xFF;
    at(AssocTabAddr + 1) = AssocTable >> 8;
    at(CommsTabAddr) = ObjectTable & 0xFF;
    at(CommsTabAddr + 1) = ObjectTable >> 8;

    // Address table: own address, then 1/0/n, 1/1/n, 1/2/n for the objects "move up/down", "step", "stop" of
    // channel n, then 1/3/0 for the central object "move up/down", in ascending order
    at(AddrTable) = ADDRESS_COUNT;
    setUInt16(AddrTable + 1, OwnAddress);
    at(AssocTable) = ASSOCIATION_COUNT;
    const unsigned channelObjects[CHANNEL_ADDRESS_GROUPS] = {COM_OBJ_UP_DOWN, COM_OBJ_SLAT, COM_OBJ_STOP};
    const uint16_t firstAddresses[CHANNEL_ADDRESS_GROUPS] = {upDownAddress(0), stepAddress(0), stopAddress(0)};
    for (unsigned group = 0; group < CHANNEL_ADDRESS_GROUPS; group++)
    {
        for (unsigned channel = 1; channel <= ChannelCount; channel++)
        {
            const unsigned index = 1 + group * ChannelCount + channel - 1;
            const uint16_t address = static_cast<uint16_t>(firstAddresses[group] + channel);
            setUInt16(AddrTable + TABLE_COUNT_SIZE + TABLE_ENTRY_SIZE * index, address);
            const unsigned association = AssocTable + TABLE_COUNT_SIZE + TABLE_ENTRY_SIZE * (index - 1);
            at(association) = index;
            at(association + 1) = FirstChannelObject + (channel - 1) * ObjectsPerChannel + channelObjects[group];
        }
    }
    const unsigned centralIndex = ADDRESS_COUNT - 1;
    setUInt16(AddrTable + TABLE_COUNT_SIZE + TABLE_ENTRY_SIZE * centralIndex, CENTRAL_UP_DOWN_ADDRESS);
    const unsigned centralAssociation = AssocTable + TABLE_COUNT_SIZE + TABLE_ENTRY_SIZE * (centralIndex - 1);
    at(centralAssociation) = centralIndex;
    at(centralAssociation + 1) = CENTRAL_UP_DOWN_OBJECT;

    at(ObjectTable) = ObjectCount;
    setUInt16(ObjectTable + 1, FlagsTable);
    for (unsigned object = 0; object < ObjectCount; object++)
    {
        const unsigned entry = ObjectTable + 3 + ObjectEntrySize * object;
        setUInt16(entry, ObjectRam + 2 * object);
        at(entry + 2) = ObjectConfig;
        const bool central = object < CENTRAL_OBJECTS;
        const bool channel = (object >= FirstChannelObject) &&
                             (((object - FirstChannelObject) % ObjectsPerChannel) <= COM_OBJ_STOP);
        uint8_t type = BYTE_1;
        if (central || channel)
        {
            type = BIT_1;
        }
        at(entry + 3) = type;
    }

    const unsigned automatic = ChannelParameters + ChannelCount * (ChannelParametersSize + AlarmSize) + AutomaticOffset;
    for (unsigned channel = 1; channel <= ChannelCount; channel++)
    {
        const unsigned parameters = ChannelParameters + (channel - 1) * ChannelParametersSize;
        at(parameters) = ShutterType;
        setUInt16(parameters + PauseChangeDirOffset, PauseChangeDirMs);
        setUInt16(parameters + OpenTimeOffset, OpenTimeS);
        at(parameters + MotorOnDelayOffset) = MotorOnDelayMs;
        at(automatic + channel - 1) = AutomaticOff;
    }
}

uint8_t& RolJalParameters::at(const unsigned address)
{
    return image[address - EepromStart];
}

void RolJalParameters::setUInt16(const unsigned address, const uint16_t value)
{
    at(address) = value >> 8;
    at(address + 1) = value & 0xFF;
}

void RolJalParameters::setChannel(const unsigned channel, const RolJalChannel& parameters)
{
    REQUIRE(((channel >= 1) && (channel <= ChannelCount)));
    const unsigned address = ChannelParameters + (channel - 1) * ChannelParametersSize;
    const bool blind = parameters.slatTimeMs != 0;
    at(address) = ShutterType;
    if (blind)
    {
        at(address) = BLIND_TYPE;
    }
    setUInt16(address + PauseChangeDirOffset, parameters.pauseChangeDirMs);
    setUInt16(address + OpenTimeOffset, parameters.openTimeS);
    setUInt16(address + CLOSE_TIME_OFFSET, parameters.closeTimeS);
    at(address + EXTENSION_OFFSET) = parameters.extensionPercent;
    at(address + MotorOnDelayOffset) = parameters.motorOnDelayMs;
    setUInt16(address + SHORT_TIME_OFFSET, parameters.shortTimeMs);
    setUInt16(address + SLAT_TIME_OFFSET, parameters.slatTimeMs);
    at(address + OPERATION_OFFSET) &= static_cast<uint8_t>(~SHORT_OPERATION_Msk);
    if ((!blind) && (parameters.shortTimeMs != 0))
    {
        at(address + OPERATION_OFFSET) |= SHORT_OPERATION_Msk;
    }
}

void RolJalParameters::disableChannel(const unsigned channel)
{
    REQUIRE(((channel >= 1) && (channel <= ChannelCount)));
    at(ChannelParameters + (channel - 1) * ChannelParametersSize) = INACTIVE_TYPE;
}

void RolJalParameters::enableCentral(const unsigned channel)
{
    REQUIRE(((channel >= 1) && (channel <= ChannelCount)));
    const unsigned channelsEnd = ChannelParameters + ChannelCount * (ChannelParametersSize + AlarmSize);
    at(channelsEnd + CENTRAL_OFFSET + channel - 1) = CENTRAL_ON;
}

std::vector<uint8_t> RolJalParameters::eepromImage() const
{
    return image;
}

RolJalDevice::RolJalDevice() :
    ScenarioDevice(&bcu),
    sampling([this](bool) {
        sample();
        // ScenarioDevice lets the time stand in its passes of the main loop
        if (wfiSystemTimeInc == 0)
        {
            setMillis(millis() + 1);
        }
        return false;
    })
{
    seen = {};
    insideInterrupt = false;
    primask = 0;
    held.clear();
    insideBegin = false;
    for (auto& action: actions)
    {
        action = nullptr;
    }
}

RolJalDevice::~RolJalDevice()
{
    for (auto& action: actions)
    {
        action = nullptr;
    }
}

void RolJalDevice::powerUp(const RolJalParameters& parameters)
{
    // The ADC timer divides the core clock by SYSAHBCLKDIV, which the emulation leaves at 0
    _LPC_SYSCON.SYSAHBCLKDIV = 1;
    busHigh = true;
    // The fixture has cleared the GPIO: the read-back pin of the hand actuation would read low, all buttons pressed.
    // It has a pull-up, no button is pressed.
    digitalWrite(READBACK_PIN, 1);

    // The user EEPROM of the rol-jal stays in the flash (UserEepromFlash): the image goes to the last sector, as
    // after a download. The last byte of the image (0) marks it valid.
    bcuUnderTest = &bcu;
    IAP_Init_Flash(0xFF);
    const std::vector<uint8_t> image = parameters.eepromImage();
    memcpy(FLASH_BASE_ADDRESS + iapFlashSize() - FLASH_SECTOR_SIZE, image.data(), image.size());
    userEepromFlash.reload();

    // Erasing the flash took the page of the bus fail storage, and its memory mapper still holds the allocation of the
    // case before. Construct the storage again before setup() reads it, as at power-up.
    at(StartPoint::BeforeRecall, []() {
        new (&AppNovSetting) NonVolatileSetting(BusFailStorage, BusFailStorageSize);
    });

    setMillis(0);
    wfiSystemTimeInc = 1; // delay() of the application start needs a running time
    setup();
    wfiSystemTimeInc = 0;
    startBus();
    settle();
    clearSent();
    REQUIRE_FALSE(busVoltageMonitor.busFailed());
}

void RolJalDevice::setBusVoltage(const bool high)
{
    busHigh = high;
}

void RolJalDevice::sampleNow()
{
    sample();
}

void RolJalDevice::sample()
{
    adcInterrupt([this]() {
        if (busHigh)
        {
            feed(SampleHigh);
        }
        else
        {
            feed(SampleLow);
        }
    });
}

void RolJalDevice::qualifiedFailure()
{
    busHigh = false;
    adcInterrupt([]() {
        for (unsigned i = 0; i < SettlingSamples; i++)
        {
            feed(SampleLow);
        }
        setMillis(millis() + busVoltageMonitor.getBusVoltageFailTimeMs());
        feed(SampleLow);
    });
}

void RolJalDevice::qualifiedReturn()
{
    busHigh = true;
    adcInterrupt([]() {
        for (unsigned i = 0; i < SettlingSamples; i++)
        {
            feed(SampleHigh);
        }
        setMillis(millis() + busVoltageMonitor.getBusVoltageReturnTimeMs());
        feed(SampleHigh);
    });
}

void RolJalDevice::pass(const bool app)
{
    const unsigned before = millis();
    if (app)
    {
        loop();
    }
    else
    {
        loop_noapp();
    }
    if (millis() == before)
    {
        idle(1); // loop_noapp() of the rol-jal does not wait
    }
}

void RolJalDevice::runFor(const unsigned milliseconds)
{
    const unsigned end = millis() + milliseconds;
    unsigned passes = 0;
    while (millis() < end)
    {
        pass(bcu.applicationRunning());
        passes++;
        REQUIRE(passes < MaxPasses);
    }
}

void RolJalDevice::idle(const unsigned milliseconds)
{
    for (unsigned i = 0; i < milliseconds; i++)
    {
        sample();
        setMillis(millis() + 1);
    }
}

void RolJalDevice::passLoop()
{
    loop();
}

void RolJalDevice::passLoopNoApp()
{
    loop_noapp();
}

void RolJalDevice::at(const StartPoint point, std::function<void()> action)
{
    actions[static_cast<unsigned>(point)] = std::move(action);
}

void RolJalDevice::receiveUpDown(const unsigned channel, const unsigned value)
{
    REQUIRE(((channel >= 1) && (channel <= ChannelCount)));
    receiveWrite(upDownAddress(channel), value);
}

void RolJalDevice::receiveStep(const unsigned channel, const unsigned value)
{
    REQUIRE(((channel >= 1) && (channel <= ChannelCount)));
    receiveWrite(stepAddress(channel), value);
}

void RolJalDevice::receiveStop(const unsigned channel)
{
    REQUIRE(((channel >= 1) && (channel <= ChannelCount)));
    receiveWrite(stopAddress(channel), 1);
}

void RolJalDevice::receiveCentralUpDown(const unsigned value)
{
    receiveWrite(CENTRAL_UP_DOWN_ADDRESS, value);
}

void RolJalDevice::receiveUpDownDuringStart(const unsigned channel, const unsigned value)
{
    REQUIRE(((channel >= 1) && (channel <= ChannelCount)));
    const uint16_t address = upDownAddress(channel);
    // Group value write from 1.1.20 with the value in the six lower bits, as ScenarioDevice::receiveWrite()
    uint8_t telegram[] = {0xBC, 0x11, 0x14, static_cast<uint8_t>(address >> 8), static_cast<uint8_t>(address & 0xFF),
                          0xE1, 0x00, static_cast<uint8_t>(APCI_GROUP_VALUE_WRITE_PDU | (value & 0x3F)), 0};
    const unsigned length = sizeof(telegram);
    uint8_t checksum = 0xFF;
    for (unsigned i = 0; i < length - 1; i++)
    {
        checksum ^= telegram[i];
    }
    telegram[length - 1] = checksum;
    memcpy(bcu.bus->telegram, telegram, length);
    bcu.bus->telegramLen = length;
    bcu.processTelegram(bcu.bus->telegram, bcu.bus->telegramLen);
}

unsigned RolJalDevice::relays() const
{
    unsigned result = 0;
    for (unsigned output = 0; output < NO_OF_OUTPUTS; output++)
    {
        if (digitalRead(outputPins[output]) != 0)
        {
            result |= 1u << output;
        }
    }
    return result;
}

int RolJalDevice::position(const unsigned channel) const
{
    REQUIRE(((channel >= 1) && (channel <= ChannelCount)));
    Channel* chn = channels[channel - 1];
    if (chn == nullptr)
    {
        return -1;
    }
    return chn->currentPosition();
}

int RolJalDevice::slatPosition(const unsigned channel) const
{
    REQUIRE(((channel >= 1) && (channel <= ChannelCount)));
    Channel* chn = channels[channel - 1];
    if ((chn == nullptr) || (chn->channelType() != Channel::BLIND))
    {
        return -1;
    }
    return static_cast<Blind*>(chn)->currentSlatPosition();
}

const BusFailProbes& RolJalDevice::probes() const
{
    return seen;
}

void RolJalDevice::clearProbes()
{
    seen = {};
}

void busFailReach(const StartPoint point)
{
    auto& action = actions[static_cast<unsigned>(point)];
    if (action == nullptr)
    {
        return;
    }
    const std::function<void()> once = std::move(action);
    action = nullptr;
    once();
}

// Probes through the linker option --wrap: the application calls these functions of other objects
extern "C"
{
    bool __real__ZN18NonVolatileSetting13RecallAppDataEPhj(NonVolatileSetting* self, unsigned char* data,
                                                          unsigned int size);
    bool __real__ZN18NonVolatileSetting13StoreApplDataEPhj(NonVolatileSetting* self, unsigned char* data,
                                                          unsigned int size);
    void __real__ZN4BCU25beginEiii(BCU2* self, int manufacturer, int deviceType, int version);
    void __real__ZN3Bus5beginEt(Bus* self, uint16_t physicalAddress);
    void __real__ZN7BcuBase15stopImmediatelyEv(BcuBase* self);
    void __real__Z15initApplicationPsS_(short* channelPositions, short* channelSlatPositions);
    void __real__ZN7Channel7initPWMEi(int pwmPin);
    void __real__ZN10BusVoltage6enableEv(BusVoltage* self);

    bool __wrap__ZN18NonVolatileSetting13RecallAppDataEPhj(NonVolatileSetting* self, unsigned char* data,
                                                          unsigned int size)
    {
        seen.recalls++;
        busFailReach(StartPoint::BeforeRecall);
        const bool result = __real__ZN18NonVolatileSetting13RecallAppDataEPhj(self, data, size);
        busFailReach(StartPoint::AfterRecall);
        return result;
    }

    bool __wrap__ZN18NonVolatileSetting13StoreApplDataEPhj(NonVolatileSetting* self, unsigned char* data,
                                                          unsigned int size)
    {
        seen.stores++;
        return __real__ZN18NonVolatileSetting13StoreApplDataEPhj(self, data, size);
    }

    void __wrap__ZN4BCU25beginEiii(BCU2* self, const int manufacturer, const int deviceType, const int version)
    {
        seen.begins++;
        insideBegin = true;
        __real__ZN4BCU25beginEiii(self, manufacturer, deviceType, version);
        insideBegin = false;
        busFailReach(StartPoint::AfterBegin);
    }

    void __wrap__ZN3Bus5beginEt(Bus* self, const uint16_t physicalAddress)
    {
        if (insideBegin)
        {
            busFailReach(StartPoint::InsideBegin);
        }
        __real__ZN3Bus5beginEt(self, physicalAddress);
    }

    void __wrap__ZN7BcuBase15stopImmediatelyEv(BcuBase* self)
    {
        seen.stops++;
        if (insideBegin)
        {
            seen.stopsInsideBegin++;
        }
        __real__ZN7BcuBase15stopImmediatelyEv(self);
    }

    void __wrap__Z15initApplicationPsS_(short* channelPositions, short* channelSlatPositions)
    {
        seen.inits++;
        __real__Z15initApplicationPsS_(channelPositions, channelSlatPositions);
        busFailReach(StartPoint::AfterInit);
    }

    void __wrap__ZN7Channel7initPWMEi(const int pwmPin)
    {
        busFailReach(StartPoint::InsideInit);
        __real__ZN7Channel7initPWMEi(pwmPin);
    }

    void __wrap__ZN10BusVoltage6enableEv(BusVoltage* self)
    {
        seen.monitorStarts++;
        __real__ZN10BusVoltage6enableEv(self);
    }
}

// Interrupt mask of the main loop (bus_return.h): an ADC interrupt held back by it comes in when the mask ends
uint32_t busReturnLock()
{
    busFailReach(StartPoint::Lock);
    const uint32_t previous = primask;
    primask = 1;
    seen.locks++;
    busFailReach(StartPoint::Masked);
    return previous;
}

void busReturnUnlock(const uint32_t previous)
{
    primask = previous;
    if (primask != 0)
    {
        return;
    }
    std::vector<std::function<void()>> pending;
    pending.swap(held);
    for (const auto& handler: pending)
    {
        adcInterrupt(handler);
    }
}
