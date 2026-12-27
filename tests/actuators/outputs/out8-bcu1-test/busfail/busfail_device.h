/*
 *  busfail_device.h - The out8 with bus voltage monitoring (BUSFAIL) on the host: bus voltage, ADC interrupt, probes
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef BUSFAIL_DEVICE_H_
#define BUSFAIL_DEVICE_H_

#include "out8_scenario.h"
#include "wait_hook.h"
#include <cstdint>
#include <functional>

/** Places in the start of the application where a case lets the ADC interrupt come in. */
enum class StartPoint : uint8_t
{
    BeforeRecall,   //!< the stored relay state is about to be read
    AfterRecall,    //!< the stored relay state was read
    InsideBegin,    //!< bcu.begin() has set up the BCU, the bus is not started yet
    AfterBegin,     //!< bcu.begin() is done
    RelayRelease,   //!< Outputs::begin(), the relays get their start-up state
    Lock,           //!< a section of busReturnLock() begins, interrupts not masked yet
    Masked,         //!< inside a section of busReturnLock(), an ADC interrupt is held back until it ends
    Count
};

/** What the probes saw since the last clearProbes(). */
struct BusFailProbes
{
    unsigned recalls = 0;         //!< reads of the stored relay state
    unsigned stores = 0;          //!< writes of the relay state to the flash
    unsigned begins = 0;          //!< bcu.begin() of the application
    unsigned stops = 0;           //!< bcu.stopImmediately()
    unsigned stopsInsideBegin = 0; //!< bcu.stopImmediately() while bcu.begin() runs
    unsigned relayReleases = 0;   //!< Outputs::begin()
    unsigned monitorStarts = 0;   //!< BusVoltage::enable()
    unsigned locks = 0;           //!< sections of busReturnLock()
    unsigned interruptsHeld = 0;  //!< ADC interrupts held back by busReturnLock()
    unsigned transmitRequests = 0;       //!< objectWrite(), a com object value to send
    unsigned transmitRequestsMasked = 0; //!< objectWrite() inside a section of busReturnLock()
};

/**
 * @brief The out8 with BUSFAIL: the case sets the bus voltage, the ADC interrupt of the real monitor
 *        (common/bus_voltage) qualifies it.
 * @details Every wait of the application (delay(), waitForInterrupt()) samples the bus voltage once and lasts
 *          1 ms of simulated time, also in the passes of ScenarioDevice. The ADC interrupt does not interrupt itself,
 *          as on the LPC11xx, and waits while the main loop masks the interrupts (busReturnLock()). The probes count
 *          calls through the linker option --wrap (CMakeLists.txt).
 */
class BusFailDevice : public Out8Scenario
{
public:
    BusFailDevice();
    ~BusFailDevice();

    /**
     * @brief Cold start with the parameters: setup() until the bus voltage is qualified, as at power-up.
     * @details The probes show what setup() did until a case clears them.
     */
    void powerUp(const Out8Parameters& parameters);
    /** As powerUp(), but the telegrams the application sends while starting stay observable. */
    void powerUpKeepingSent(const Out8Parameters& parameters);

    /**
     * @brief Result of the floating analog input that setup() reads as random number for the delayed start
     *        (chooseAppStartDelay(), app_out8.cpp); set it before powerUp().
     * @details Without a call the Release build waits one pass of 500 ms, as the Debug build always does.
     */
    void setFloatingInput(uint32_t sample);
    /** Bus voltage high (above the return threshold) or low (below the failure threshold). */
    void setBusVoltage(bool high);
    /** One sample of the bus voltage, as the ADC interrupt in a wait. */
    void sampleNow();
    /** A failure qualified at once by the ADC interrupt, from within the application (see StartPoint). */
    void qualifiedFailure();
    /** A return qualified at once by the ADC interrupt, from within the application. */
    void qualifiedReturn();

    /** Passes of the main loop of the sblib for about the given time; the entry follows applicationRunning(). */
    void runFor(unsigned milliseconds);
    /** Time passes with the ADC interrupt sampling, the main loop does not run (a long pass of it). */
    void idle(unsigned milliseconds);
    /** One pass of the main loop through loop() or loop_noapp(), whichever the case names. */
    void passLoop();
    void passLoopNoApp();

    /** The action runs once when the start of the application reaches the point, then the start goes on. */
    void at(StartPoint point, std::function<void()> action);

    /** Contacts of all outputs, bit n for output n + 1. */
    [[nodiscard]] unsigned contacts() const;

    [[nodiscard]] const BusFailProbes& probes() const;
    void clearProbes();

private:
    void sample();
    /** Bus voltage high, the floating input set and the bus fail storage constructed again before setup() reads it. */
    void prepareColdStart();

    WaitHook sampling;
    bool busHigh = true;
    uint32_t floatingSample;
};

/** Called by the probes (busfail_device.cpp) when the start of the application reaches a point. */
void busFailReach(StartPoint point);

#endif /* BUSFAIL_DEVICE_H_ */
