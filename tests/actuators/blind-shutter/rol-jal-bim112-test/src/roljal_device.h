/*
 *  roljal_device.h - The rol-jal-bim112 with bus voltage monitoring (BUSFAIL) on the host: user EEPROM image, bus
 *                    voltage, ADC interrupt, probes
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef ROLJAL_DEVICE_H_
#define ROLJAL_DEVICE_H_

#include "host_test.h"
#include "scenario_device.h"
#include "wait_hook.h"
#include <cstdint>
#include <functional>
#include <vector>

/** @brief Restores the emulated power-on state before each case. */
struct RolJalTestFixture : HostTestFixture
{
    RolJalTestFixture();
};

/** Parameters of a channel on its page in the ETS, as far as the cases set them. */
struct RolJalChannel
{
    uint16_t openTimeS = 0;        //!< travel time up
    uint16_t closeTimeS = 0;       //!< travel time down
    uint8_t extensionPercent = 0;  //!< travel extension at the end positions, percent of the travel time
    uint16_t pauseChangeDirMs = 0; //!< reversing pause
    uint8_t motorOnDelayMs = 0;    //!< start delay of the motor after its relay
    uint16_t shortTimeMs = 0;      //!< short operation of a shutter or step of the slats of a blind, 0: off
    uint16_t slatTimeMs = 0;       //!< blind: time of the slats from open to closed; 0: the channel is a shutter
};

/**
 * @brief Parameters of the rol-jal-bim112 for one case and the user EEPROM image built from them.
 * @details Every channel is a shutter with 10 s for a full move up and down and 100 ms pause on a change of
 *          direction, the motor starts 10 ms after its relay. The tables of the BCU are loaded: the objects
 *          "move up/down", "step" and "stop" of channel n have the group addresses 1/0/n, 1/1/n and 1/2/n, the
 *          central object "move up/down" has 1/3/0. Channels are counted from 1.
 */
class RolJalParameters
{
public:
    RolJalParameters();

    /** The channel becomes a blind (slat time set) or a shutter with the parameters. */
    void setChannel(unsigned channel, const RolJalChannel& parameters);
    /** The channel is not active. */
    void disableChannel(unsigned channel);
    /** The channel follows the central objects. */
    void enableCentral(unsigned channel);

    /** Image of the user EEPROM 0x3F00..0x4AFF, as it is in the flash. */
    [[nodiscard]] std::vector<uint8_t> eepromImage() const;

private:
    uint8_t& at(unsigned address);
    void setUInt16(unsigned address, uint16_t value);

    std::vector<uint8_t> image;
};

/** Group address of the object "move up/down" of a channel 1..4. */
constexpr uint16_t upDownAddress(unsigned channel)
{
    return groupAddress(1, 0, channel);
}

/** Group address of the object "step" (stop, slats open/close) of a channel 1..4. */
constexpr uint16_t stepAddress(unsigned channel)
{
    return groupAddress(1, 1, channel);
}

/** Group address of the object "stop" of a channel 1..4. */
constexpr uint16_t stopAddress(unsigned channel)
{
    return groupAddress(1, 2, channel);
}

/** Group address of the central object "move up/down" of all channels. */
constexpr uint16_t CENTRAL_UP_DOWN_ADDRESS = groupAddress(1, 3, 0);

/** Places in the start of the application where a case lets the ADC interrupt come in. */
enum class StartPoint : uint8_t
{
    BeforeRecall, //!< the stored positions are about to be read
    AfterRecall,  //!< the stored positions were read
    InsideBegin,  //!< bcu.begin() has set up the BCU, the bus is not started yet
    AfterBegin,   //!< bcu.begin() is done
    InsideInit,   //!< initApplication() starts the PWM, the channels are not created yet
    AfterInit,    //!< initApplication() is done
    Lock,         //!< a section of busReturnLock() begins, interrupts not masked yet
    Masked,       //!< inside a section of busReturnLock(), an ADC interrupt is held back until it ends
    Count
};

/** What the probes saw since the last clearProbes(). */
struct BusFailProbes
{
    unsigned recalls = 0;          //!< reads of the stored positions
    unsigned stores = 0;           //!< writes of the positions to the flash
    unsigned begins = 0;           //!< bcu.begin() of the application
    unsigned stops = 0;            //!< bcu.stopImmediately()
    unsigned stopsInsideBegin = 0; //!< bcu.stopImmediately() while bcu.begin() runs
    unsigned inits = 0;            //!< initApplication()
    unsigned monitorStarts = 0;    //!< BusVoltage::enable()
    unsigned locks = 0;            //!< sections of busReturnLock()
    unsigned interruptsHeld = 0;   //!< ADC interrupts held back by busReturnLock()
};

/**
 * @brief The rol-jal-bim112 with BUSFAIL: the case sets the bus voltage, the ADC interrupt of the real monitor
 *        (common/bus_voltage) qualifies it.
 * @details Every wait of the application (delay(), waitForInterrupt()) samples the bus voltage once and lasts 1 ms
 *          of simulated time; a pass of the main loop without a wait lasts 1 ms as well. The ADC interrupt does not
 *          interrupt itself, as on the LPC11xx, and waits while the main loop masks the interrupts. The probes count
 *          calls through the linker option --wrap (CMakeLists.txt).
 */
class RolJalDevice : public ScenarioDevice
{
public:
    RolJalDevice();
    ~RolJalDevice();

    /** Cold start with the parameters: setup() until the bus voltage is qualified, as at power-up. */
    void powerUp(const RolJalParameters& parameters);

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

    /** The object "move up/down" of the channel receives 0 (up) or 1 (down). */
    void receiveUpDown(unsigned channel, unsigned value);
    /** The object "step" of the channel receives 0 (up) or 1 (down). */
    void receiveStep(unsigned channel, unsigned value);
    /** The object "stop" of the channel receives a telegram. */
    void receiveStop(unsigned channel);
    /** The central object "move up/down" receives 0 (up) or 1 (down). */
    void receiveCentralUpDown(unsigned value);
    /**
     * @brief The same telegram while the start of the application runs (from an action of at()): the BCU takes it,
     *        the main loop does not run until the start has ended.
     */
    void receiveUpDownDuringStart(unsigned channel, unsigned value);

    /** Relay outputs that are on, bit n for output n + 1 (two per channel: up, down). */
    [[nodiscard]] unsigned relays() const;
    /** Position 0..255 of the channel 1..4, -1 without a channel. */
    [[nodiscard]] int position(unsigned channel) const;
    /** Position 0..255 of the slats of the channel 1..4, -1 without a blind. */
    [[nodiscard]] int slatPosition(unsigned channel) const;

    [[nodiscard]] const BusFailProbes& probes() const;
    void clearProbes();

private:
    void sample();
    void pass(bool app);

    WaitHook sampling;
    bool busHigh = true;
};

/** Called by the probes when the start of the application reaches a point. */
void busFailReach(StartPoint point);

#endif /* ROLJAL_DEVICE_H_ */
