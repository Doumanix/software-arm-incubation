/*
 *  host_test.cpp - Common base of the host tests of the applications
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "host_test.h"
#include <sblib/io_pin_names.h>
#include <cstring>
#include <new>

extern unsigned int wfiSystemTimeInc;
extern void setMillis(unsigned int newSystemTime);

HostTestFixture::HostTestFixture()
{
    setMillis(0);
    wfiSystemTimeInc = 0;
    std::memset(&_LPC_TMR16B0, 0, sizeof(_LPC_TMR16B0));
    std::memset(&_LPC_TMR16B1, 0, sizeof(_LPC_TMR16B1));
    std::memset(&_LPC_TMR32B0, 0, sizeof(_LPC_TMR32B0));
    std::memset(&_LPC_TMR32B1, 0, sizeof(_LPC_TMR32B1));
    std::memset(&_LPC_GPIO0, 0, sizeof(_LPC_GPIO0));
    std::memset(&_LPC_GPIO1, 0, sizeof(_LPC_GPIO1));
    std::memset(&_LPC_GPIO2, 0, sizeof(_LPC_GPIO2));
    std::memset(&_LPC_GPIO3, 0, sizeof(_LPC_GPIO3));
    std::memset(&_LPC_IOCON, 0, sizeof(_LPC_IOCON));
    std::memset(&_LPC_SYSCON, 0, sizeof(_LPC_SYSCON));
    // The sblib divides by SYSAHBCLKDIV (analogBegin()), 0 would stop the system clock (UM10398 Table 20)
    constexpr uint32_t SYSAHBCLKDIV_RESET_VALUE = 1;
    _LPC_SYSCON.SYSAHBCLKDIV = SYSAHBCLKDIV_RESET_VALUE;
    std::memset(&_NVIC, 0, sizeof(_NVIC));
    SystemCoreClock = 48000000;
}

/**
 * @brief Restores the parts of the global BCU that do not depend on its mask, after its com objects.
 */
static void resetBusAndMemory(BcuDefault* currentBcu)
{
    auto* bus = currentBcu->bus;
    auto* callback = bus->callBack;
    bus->~Bus();
    new (bus) Bus(currentBcu->addrTables, timer16_1, PIN_EIB_RX, PIN_EIB_TX, CAP0, TIMER_MATCH_MAT0, callback);
    std::memset(currentBcu->userRam->userRamData, 0, currentBcu->userRam->sizeTotal + UserRam::ShadowSize);
    currentBcu->userRam->_status = 0;
    // With a backend (e.g. UserEepromFlash) there is no mirror, the case loads the backend itself
    if (currentBcu->userEeprom->mirror() != nullptr)
    {
        std::memset(currentBcu->userEeprom->mirror(), 0, currentBcu->userEeprom->sizeTotal);
    }
    currentBcu->userEeprom->modified(false);
    std::memset(currentBcu->sendTelegram, 0, TelegramBufferSize);
    std::memset(currentBcu->sendConnectedTelegram, 0, TelegramBufferSize);
    std::memset(currentBcu->sendConnectedTelegram2, 0, TelegramBufferSize);
    currentBcu->restartType = RestartType::None;
    currentBcu->restartSendDisconnect = false;
    currentBcu->restartTimeout.stop();
    currentBcu->sendGrpTelEnabled = false;
    currentBcu->groupTelSent = 0;
    currentBcu->groupTelWaitMillis = DEFAULT_GROUP_TEL_WAIT_MILLIS;
}

void resetGlobalBcu(BCU1* currentBcu)
{
    auto* objects = static_cast<ComObjectsBCU1*>(currentBcu->comObjects);
    objects->~ComObjectsBCU1();
    new (objects) ComObjectsBCU1(currentBcu);
    resetBusAndMemory(currentBcu);
}

void resetGlobalBcu(BCU2* currentBcu)
{
    auto* objects = static_cast<ComObjectsBCU2*>(currentBcu->comObjects);
    objects->~ComObjectsBCU2();
    new (objects) ComObjectsBCU2(currentBcu);
    resetBusAndMemory(currentBcu);
}

void startBusAfterSetup(BcuDefault* currentBcu)
{
    // The setup() of the application calls bcu.begin(), which resets the state machine of the
    // bus to Bus::INIT (Bus::begin() -> initState()). On the target the bus timer interrupt
    // moves it out of INIT, in the host emulation that interrupt has to be simulated, as the
    // test harness does in executeTestOnBcu() before it calls setup().
    _LPC_TMR16B1.IR = 4; // match interrupt MR2 of the bus timer
    currentBcu->bus->timerInterruptHandler();
    _LPC_TMR16B1.IR = 4;
    currentBcu->bus->timerInterruptHandler();
    REQUIRE(currentBcu->bus->state == Bus::IDLE);

    // BcuDefault::loop() sends at most one group telegram per DEFAULT_GROUP_TEL_WAIT_MILLIS
    // (35 ms). The steps of the test cases run the application loop once per telegram without
    // letting any time pass, so remove the rate limit to test the application logic only.
    currentBcu->groupTelWaitMillis = 0;
}

void loopBcuUntilTelegramQueued(BcuDefault* currentBcu)
{
    for (int i = currentBcu->comObjects->objectCount(); (i >= 0) && (currentBcu->bus->sendCurTelegram == nullptr); i--)
    {
        currentBcu->loop();
    }
}
