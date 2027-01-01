/*
 *  failure_while_switching.cpp - Bus voltage failure of the out8 with BUSFAIL while the main loop switches outputs
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8.h"
#include "busfail_device.h"
#include "config.h"
#include "wait_hook.h"
#include <sblib/digital_pin.h>
#include <functional>
#include "catch.hpp"

namespace
{
    constexpr unsigned OUTPUT_1 = 1;
    constexpr unsigned OUTPUT_2 = 2;
    constexpr unsigned OUTPUTS_1_2 = 0x03;                             //!< outputs 1 and 2, bit n for output n + 1
    constexpr uint8_t ONE_TIME_BASE = 1;                               //!< switch-on delay of 1 x 130 ms
    constexpr unsigned DELAY_OVER_MS = 2 * ONE_TIME_BASE * TimeBaseMs; //!< longer than that switch-on delay
    constexpr unsigned FAILURE_MS = 50;     //!< longer than the failure time of the monitor (20 ms)
    constexpr unsigned RETURN_MS = 1600;    //!< longer than the return time of the monitor (1500 ms)
    constexpr unsigned START_MS = 1000;     //!< longer than the delayed start of the application (Debug: 500 ms)
    constexpr unsigned SWITCHING_MS = 1000; //!< longer than the delay and the switching of two outputs
#ifdef BI_STABLE
    constexpr unsigned PINS_PER_OUTPUT = 2;         //!< ON pin, OFF pin (config.h)
    constexpr unsigned CLOSED_AFTER_FAILURE = 0x01; //!< output 1: a bistable relay keeps the contact of its last pulse
#else
    constexpr unsigned CLOSED_AFTER_FAILURE = 0; //!< a monostable relay opens without coil current
#endif

    /**
     * @brief Watches the relay driver pins in every wait: which contacts are closed, which closed at all.
     * @details A monostable relay is closed while its driver pin is high. A bistable relay closes with a pulse on its
     *          ON pin and opens with a pulse on its OFF pin (outputPins in config.h).
     */
    class RelayWatch
    {
    public:
        RelayWatch() :
            hook(
                    [this](bool)
                    {
                        watch();
                        return false;
                    })
        {}

        /** The action runs once in the first wait after the contact of the output closed. */
        void whenClosed(const unsigned output, std::function<void()> action)
        {
            watchedOutput = output;
            closedAction = std::move(action);
        }

        /** Contacts of all outputs, bit n for output n + 1. */
        [[nodiscard]] unsigned contacts()
        {
            watch();
            return closedNow;
        }

        /** Outputs whose contact closed since the watch was made, bit n for output n + 1. */
        [[nodiscard]] unsigned everClosed()
        {
            watch();
            return closedEver;
        }

        /** No relay driver pin is high: no coil is energised. */
        [[nodiscard]] static bool coilsOff()
        {
            for (const int pin: outputPins)
            {
                if (digitalRead(pin) != 0)
                {
                    return false;
                }
            }
            return true;
        }

    private:
        void watch()
        {
            for (unsigned channel = 0; channel < NO_OF_CHANNELS; channel++)
            {
                const unsigned mask = 1u << channel;
#ifdef BI_STABLE
                const bool closing = (digitalRead(outputPins[channel * PINS_PER_OUTPUT]) != 0);
                const bool opening = (digitalRead(outputPins[channel * PINS_PER_OUTPUT + 1]) != 0);
#else
                const bool closing = (digitalRead(outputPins[channel]) != 0);
                const bool opening = !closing;
#endif
                if (closing)
                {
                    closedNow |= mask;
                    closedEver |= mask;
                }
                if (opening)
                {
                    closedNow &= ~mask;
                }
            }
            runClosedAction();
        }

        void runClosedAction()
        {
            if ((closedAction == nullptr) || ((closedNow & (1u << (watchedOutput - 1))) == 0))
            {
                return;
            }
            const std::function<void()> once = std::move(closedAction);
            closedAction = nullptr;
            once();
        }

        WaitHook hook;
        unsigned closedNow = 0;
        unsigned closedEver = 0;
        unsigned watchedOutput = OUTPUT_1;
        std::function<void()> closedAction;
    };

    /**
     * @brief Outputs 1 and 2 with a switch-on delay, both switched on, and the main loop does not run until both
     *        delays are over: its next pass switches output 1, waits (BETWEEN_CHANNEL_DELAY_MS) and then switches
     *        output 2.
     */
    void startSwitchingTwoOutputs(BusFailDevice& device)
    {
        Out8Parameters parameters;
        parameters.switchOnDelay(OUTPUT_1, ONE_TIME_BASE).switchOnDelay(OUTPUT_2, ONE_TIME_BASE);
        device.powerUp(parameters);
        device.receiveSwitching(OUTPUT_1, 1);
        device.receiveSwitching(OUTPUT_2, 1);
        device.idle(DELAY_OVER_MS);
        device.clearProbes();
    }

    /** No output switches on after the failure, all stay off, and the return restores both of them. */
    void checkOffUntilReturn(BusFailDevice& device, RelayWatch& relays)
    {
        device.runFor(SWITCHING_MS);
        CHECK(device.probes().stores == 1);
        CHECK(device.probes().stops == 1);
        CHECK((relays.everClosed() & (1u << (OUTPUT_2 - 1))) == 0);
        CHECK(relays.contacts() == CLOSED_AFTER_FAILURE);
        CHECK(RelayWatch::coilsOff());

        device.runFor(FAILURE_MS);
        CHECK(relays.contacts() == CLOSED_AFTER_FAILURE);
        CHECK(RelayWatch::coilsOff());

        device.setBusVoltage(true);
        device.runFor(RETURN_MS + START_MS);
        CHECK(device.probes().relayReleases == 1);
        CHECK(relays.contacts() == OUTPUTS_1_2);
    }
} // namespace

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - Failure in the pause between two outputs", "[BUSFAIL]")
{
    // The ADC interrupt stops the application in the wait after output 1: the main loop goes on after it and must not
    // switch output 2, no coil stays energised. The stored relay state is that of both outputs.
    BusFailDevice device;
    RelayWatch relays;
    startSwitchingTwoOutputs(device);
    relays.whenClosed(OUTPUT_1, [&device]() { device.qualifiedFailure(); });

    checkOffUntilReturn(device, relays);
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 BUSFAIL - Failure before an output is switched", "[BUSFAIL]")
{
    // The ADC interrupt stops the application when the main loop begins to switch output 2, just before the section
    // that masks the interrupts: output 2 must not switch on.
    BusFailDevice device;
    RelayWatch relays;
    startSwitchingTwoOutputs(device);
    relays.whenClosed(OUTPUT_1,
                      [&device]() { device.at(StartPoint::Lock, [&device]() { device.qualifiedFailure(); }); });

    checkOffUntilReturn(device, relays);
}
