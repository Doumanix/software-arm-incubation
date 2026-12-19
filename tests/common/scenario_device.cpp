/*
 *  scenario_device.cpp - Steps and observations of scenario tests of the applications on the host
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "scenario_device.h"
#include "catch.hpp"
#include "sblib/main.h"
#include "sblib/timer.h"
#include <sblib/eib/knx_lpdu.h>
#include <sblib/internal/iap.h>
#include <cstring>

extern unsigned int wfiSystemTimeInc;
extern void setMillis(unsigned int newSystemTime);

namespace
{
    constexpr int MaxSettlePasses = 64;
    constexpr size_t MaxWriteDataBytes = 14; //!< APDU length 15 of a standard frame
} // namespace

ScenarioDevice::ScenarioDevice(BcuDefault* currentBcu) :
    currentBcu(currentBcu)
{}

ScenarioDevice::~ScenarioDevice()
{
    wfiSystemTimeInc = 0;
}

void ScenarioDevice::start(const std::vector<uint8_t>& eepromImage, const int manufacturer, const int deviceType,
                           const int version)
{
    startKeepingSent(eepromImage, manufacturer, deviceType, version);
    // The power-up traffic is not part of a scenario
    clearSent();
}

void ScenarioDevice::startKeepingSent(const std::vector<uint8_t>& eepromImage, const int32_t manufacturer,
                                      const int32_t deviceType, const int32_t version)
{
    // Same steps as executeTestOnBcu() of the sblib test framework up to the first test step
    bcuUnderTest = currentBcu;
    IAP_Init_Flash(0xFF);
    UserEeprom* eeprom = currentBcu->userEeprom;
    REQUIRE(eepromImage.size() <= eeprom->sizeTotal);
    for (size_t i = 0; i < eepromImage.size(); i++)
    {
        (*eeprom)[eeprom->startAddr() + i] = eepromImage[i];
    }
    memcpy(FLASH_BASE_ADDRESS + iapFlashSize() - FLASH_SECTOR_SIZE, eeprom->mirror(), eepromImage.size());
    currentBcu->begin(manufacturer, deviceType, version);
    // setup() of the application calls bcu.begin() again, which restores the rate limit; startBus() removes it
    startBus();

    setMillis(0);
    wfiSystemTimeInc = 1; // delay() of the application start needs a running time
    setup();
    wfiSystemTimeInc = 0;
    startBus();
    settle();
}

void ScenarioDevice::startBus()
{
    startBusAfterSetup(currentBcu);
}

void ScenarioDevice::transmitQueuedTelegram()
{
    // Same handling as _handleTx() and _handleBusSendingInterrupt() of the test framework, without a reference telegram
    Bus* bus = currentBcu->bus;
    if (bus->state == Bus::WAIT_50BT_FOR_NEXT_RX_OR_PENDING_TX_OR_IDLE)
    {
        bus->timerInterruptHandler();
    }
    REQUIRE(bus->sendCurTelegram != nullptr);

    const uint8_t* tel = bus->sendCurTelegram;
    const unsigned length = tel[5] & 0x0F;
    SentTelegram telegram;
    telegram.destination = static_cast<uint16_t>((tel[3] << 8) | tel[4]);
    telegram.apci = static_cast<uint16_t>(((tel[6] & 0x03) << 8) | (tel[7] & 0xC0));
    if (length > 1)
    {
        telegram.value = tel[8];
        telegram.data.assign(tel + 8, tel + 7 + length);
    }
    else
    {
        telegram.value = tel[7] & 0x3F;
        telegram.data.push_back(static_cast<uint8_t>(telegram.value));
    }
    sent.push_back(telegram);

    if (bus->state == Bus::SEND_START_BIT)
    {
        _LPC_TMR16B1.TC += 10;
        bus->state = Bus::SEND_END_OF_TX;
        bus->timerInterruptHandler();
        if (bus->state == Bus::SEND_WAIT_FOR_RX_ACK_WINDOW) // the device requests an ACK -> inject one
        {
            bus->telegram[0] = bus->currentByte = SB_BUS_ACK;
            bus->telegramLen = 1;
            bus->state = Bus::RECV_WAIT_FOR_STARTBIT_OR_TELEND;
            bus->nextByteIndex = 1;
            bus->parity = 1;
            _LPC_TMR16B1.IR = 0;
            bus->timerInterruptHandler();
            bus->telegramLen = 0;
            LPC_TMR16B1->IR = 0x00;
        }
    }
    REQUIRE(((bus->state == Bus::IDLE) || (bus->state == Bus::WAIT_50BT_FOR_NEXT_RX_OR_PENDING_TX_OR_IDLE)));
    REQUIRE(bus->sendCurTelegram == nullptr);
}

void ScenarioDevice::settle()
{
    for (int pass = 0; pass < MaxSettlePasses; pass++)
    {
        LPC_TMR16B1->IR = 0x00;
        currentBcu->userEeprom->userEepromModified = false;
        loop();
        loopBcuUntilTelegramQueued(currentBcu);
        if (currentBcu->bus->sendCurTelegram == nullptr)
        {
            return;
        }
        transmitQueuedTelegram();
    }
    FAIL("the application does not stop sending telegrams");
}

void ScenarioDevice::receiveWrite(const uint16_t address, const unsigned value)
{
    // Group value write with the value in the six lower bits
    receiveTelegram(address, static_cast<uint8_t>(APCI_GROUP_VALUE_WRITE_PDU | (value & 0x3F)), {});
}

void ScenarioDevice::receiveWriteData(const uint16_t address, const std::vector<uint8_t>& data)
{
    // Group value write with the value in the data bytes behind the APCI
    REQUIRE(data.size() >= 1);
    REQUIRE(data.size() <= MaxWriteDataBytes);
    receiveTelegram(address, APCI_GROUP_VALUE_WRITE_PDU, data);
}

void ScenarioDevice::receiveResponse(const uint16_t address, const uint32_t value)
{
    // Group value response with the value in the six lower bits
    receiveTelegram(address, static_cast<uint8_t>(APCI_GROUP_VALUE_RESPONSE_PDU | (value & 0x3F)), {});
}

void ScenarioDevice::receiveResponseData(const uint16_t address, const std::vector<uint8_t>& data)
{
    // Group value response with the value in the data bytes behind the APCI, as long as a group write
    REQUIRE(data.size() >= 1);
    REQUIRE(data.size() <= MaxWriteDataBytes);
    receiveTelegram(address, APCI_GROUP_VALUE_RESPONSE_PDU, data);
}

void ScenarioDevice::receiveRead(const uint16_t address)
{
    receiveTelegram(address, APCI_GROUP_VALUE_READ_PDU, {});
}

void ScenarioDevice::receiveTelegram(const uint16_t address, const uint8_t apci, const std::vector<uint8_t>& data)
{
    uint8_t bytes[TelegramBufferSize] = {0};
    bytes[0] = 0xBC; // control, low priority
    bytes[1] = 0x11; // source 1.1.20
    bytes[2] = 0x14;
    bytes[3] = address >> 8; // destination group address
    bytes[4] = address & 0xFF;
    bytes[5] = static_cast<uint8_t>(0xE1 + data.size()); // group address, APDU length: APCI byte and data bytes
    bytes[6] = 0x00;
    bytes[7] = apci;
    for (size_t i = 0; i < data.size(); i++)
    {
        bytes[8 + i] = data[i];
    }
    const unsigned length = static_cast<unsigned>(9 + data.size());
    uint8_t checksum = 0xFF;
    for (unsigned i = 0; i < length - 1; i++)
    {
        checksum ^= bytes[i];
    }
    bytes[length - 1] = checksum;

    Bus* bus = currentBcu->bus;
    LPC_TMR16B1->IR = 0x00;
    memcpy(bus->telegram, bytes, length);
    bus->telegramLen = length;
    currentBcu->processTelegram(bus->telegram, bus->telegramLen);
    REQUIRE(bus->telegramLen == 0);
    settle();
}

void ScenarioDevice::advanceTime(const unsigned milliseconds)
{
    setMillis(millis() + milliseconds);
    settle();
}

std::vector<unsigned> ScenarioDevice::sentValues(const uint16_t address, const ApciCommand apci) const
{
    std::vector<unsigned> values;
    for (size_t i = 0; i < sent.size(); i++)
    {
        if ((sent[i].destination == address) && (sent[i].apci == apci))
        {
            values.push_back(sent[i].value);
        }
    }
    return values;
}

size_t ScenarioDevice::sentCount(const uint16_t address, const ApciCommand apci) const
{
    size_t count = 0;
    for (size_t i = 0; i < sent.size(); i++)
    {
        if ((sent[i].destination == address) && (sent[i].apci == apci))
        {
            count++;
        }
    }
    return count;
}

size_t ScenarioDevice::sentCount() const
{
    return sent.size();
}

const std::vector<SentTelegram>& ScenarioDevice::sentTelegrams() const
{
    return sent;
}

void ScenarioDevice::clearSent()
{
    sent.clear();
}
