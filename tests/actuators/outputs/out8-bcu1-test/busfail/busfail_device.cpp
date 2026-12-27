/*
 *  busfail_device.cpp - The out8 with bus voltage monitoring (BUSFAIL) on the host: bus voltage, ADC interrupt, probes
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "busfail_device.h"
#include "app_main.h"
#include "app_out8.h"
#include "bus_return.h"
#include "outputs.h"
#include "catch.hpp"
#include <sblib/main.h>
#include <sblib/eib/bus.h>
#include <sblib/eib/com_objects.h>
#include <new>
#include <vector>

extern unsigned int wfiSystemTimeInc;
extern NonVolatileSetting AppNovSetting;
extern void setMillis(unsigned int newSystemTime);

namespace
{
    constexpr uint32_t AdcDone = 0x80000000;
    // 10 bit samples, the monitor converts them to mV at the pin (3405 mV full scale) and compares them with the
    // thresholds of config.h converted by AppCallback::convertmVAD()
    constexpr uint32_t SampleHigh = 700; //!< about 2330, above the return threshold (26 V: 2029)
    constexpr uint32_t SampleLow = 300;  //!< about 998, below the failure threshold (24 V: 1950)
    constexpr uint32_t ADC_DR_V_VREF_Pos = 6; //!< result in AD0DR0 to AD0DR7 (UM10398 Table 367)
    /** (1 % 20) * 500 ms in chooseAppStartDelay() (app_out8.cpp): one pass of delayAppStart() */
    constexpr uint32_t ONE_START_PASS_SAMPLE = 1;
    constexpr unsigned SettlingSamples = 3; //!< samples until the mean of the monitor follows a new level
    constexpr unsigned MaxPasses = 100000;
    constexpr unsigned BusFailStorage = 0xEE00;   //!< flash address of the bus fail storage, as AppNovSetting
    constexpr unsigned BusFailStorageSize = 0x100; //!< its size

    BusFailProbes seen;
    bool insideInterrupt = false;
    uint32_t primask = 0;                          //!< interrupt mask of the main loop, busReturnLock()
    std::vector<std::function<void()>> held;      //!< ADC interrupts held back by the mask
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

BusFailDevice::BusFailDevice() :
    sampling([this](bool) {
        sample();
        // ScenarioDevice lets the time stand in its passes of the main loop, a start of the application there
        // waits in delay() for it
        if (wfiSystemTimeInc == 0)
        {
            setMillis(millis() + 1);
        }
        return false;
    }),
    floatingSample(ONE_START_PASS_SAMPLE)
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

BusFailDevice::~BusFailDevice()
{
    for (auto& action: actions)
    {
        action = nullptr;
    }
}

void BusFailDevice::powerUp(const Out8Parameters& parameters)
{
    prepareColdStart();
    start(parameters);
    REQUIRE_FALSE(busVoltageMonitor.busFailed());
}

void BusFailDevice::powerUpKeepingSent(const Out8Parameters& parameters)
{
    prepareColdStart();
    startKeepingSent(parameters);
    REQUIRE_FALSE(busVoltageMonitor.busFailed());
}

void BusFailDevice::prepareColdStart()
{
    // The ADC timer divides the core clock by SYSAHBCLKDIV, which the emulation leaves at 0
    _LPC_SYSCON.SYSAHBCLKDIV = 1;
    busHigh = true;
    _LPC_ADC.DR[FLOATING_AD_CHANNEL] = AdcDone | (floatingSample << ADC_DR_V_VREF_Pos);
    // The start erases the emulated flash, the page of the bus fail storage is gone then, and its memory mapper still
    // holds the allocation of the case before. Construct the storage again before setup() reads it, as at power-up.
    at(StartPoint::BeforeRecall, []() {
        new (&AppNovSetting) NonVolatileSetting(BusFailStorage, BusFailStorageSize);
    });
}

void BusFailDevice::setFloatingInput(const uint32_t sample)
{
    floatingSample = sample;
}

void BusFailDevice::setBusVoltage(const bool high)
{
    busHigh = high;
}

void BusFailDevice::sampleNow()
{
    sample();
}

void BusFailDevice::sample()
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

void BusFailDevice::qualifiedFailure()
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

void BusFailDevice::qualifiedReturn()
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

void BusFailDevice::runFor(const unsigned milliseconds)
{
    const unsigned end = millis() + milliseconds;
    unsigned passes = 0;
    while (millis() < end)
    {
        if (bcu.applicationRunning())
        {
            loop();
        }
        else
        {
            loop_noapp();
        }
        passes++;
        REQUIRE(passes < MaxPasses);
    }
}

void BusFailDevice::idle(const unsigned milliseconds)
{
    for (unsigned i = 0; i < milliseconds; i++)
    {
        sample();
        setMillis(millis() + 1);
    }
}

void BusFailDevice::passLoop()
{
    loop();
}

void BusFailDevice::passLoopNoApp()
{
    loop_noapp();
}

void BusFailDevice::at(const StartPoint point, std::function<void()> action)
{
    actions[static_cast<unsigned>(point)] = std::move(action);
}

unsigned BusFailDevice::contacts() const
{
    unsigned result = 0;
    for (unsigned output = 1; output <= 8; output++)
    {
        if (contactClosed(output))
        {
            result |= 1u << (output - 1);
        }
    }
    return result;
}

const BusFailProbes& BusFailDevice::probes() const
{
    return seen;
}

void BusFailDevice::clearProbes()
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
    void __real__ZN4BCU15beginEiii(BCU1* self, int manufacturer, int deviceType, int version);
    void __real__ZN3Bus5beginEt(Bus* self, uint16_t physicalAddress);
    void __real__ZN7BcuBase15stopImmediatelyEv(BcuBase* self);
    void __real__ZN7Outputs5beginEjjj(Outputs* self, unsigned int initial, unsigned int inverted,
                                      unsigned int channelcount);
    void __real__ZN10BusVoltage6enableEv(BusVoltage* self);
    void __real__ZN10ComObjects12_objectWriteEiji(ComObjects* self, int objno, unsigned int value, int flags);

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

    void __wrap__ZN4BCU15beginEiii(BCU1* self, const int manufacturer, const int deviceType, const int version)
    {
        seen.begins++;
        const unsigned stopsBefore = seen.stops;
        insideBegin = true;
        __real__ZN4BCU15beginEiii(self, manufacturer, deviceType, version);
        insideBegin = false;
        // A start from the main loop: on the target the bus timer moves the bus out of Bus::INIT, so the start can
        // send. In setup() (time from wfiSystemTimeInc) ScenarioDevice does it. The simulated match interrupt is
        // cleared again, as ScenarioDevice::settle() does before every pass.
        if ((wfiSystemTimeInc == 0) && (seen.stops == stopsBefore))
        {
            startBusAfterSetup(self);
            _LPC_TMR16B1.IR = 0;
        }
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

    void __wrap__ZN7Outputs5beginEjjj(Outputs* self, const unsigned int initial, const unsigned int inverted,
                                      const unsigned int channelcount)
    {
        seen.relayReleases++;
        busFailReach(StartPoint::RelayRelease);
        __real__ZN7Outputs5beginEjjj(self, initial, inverted, channelcount);
    }

    void __wrap__ZN10BusVoltage6enableEv(BusVoltage* self)
    {
        seen.monitorStarts++;
        __real__ZN10BusVoltage6enableEv(self);
    }

    void __wrap__ZN10ComObjects12_objectWriteEiji(ComObjects* self, const int objno, const unsigned int value,
                                                  const int flags)
    {
        // objectWrite() requests the transmission, objectSetValue() only updates the value
        const bool transmits = (flags == COMFLAG_TRANSREQ);
        if (transmits)
        {
            seen.transmitRequests++;
        }
        if (transmits && (primask != 0))
        {
            seen.transmitRequestsMasked++;
        }
        __real__ZN10ComObjects12_objectWriteEiji(self, objno, value, flags);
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
