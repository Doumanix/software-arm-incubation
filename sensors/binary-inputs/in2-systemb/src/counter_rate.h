/*
 *  counter_rate.h - The momentary value of a counting input: impulses per hour as a value of the object 1.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_COUNTER_RATE_H_
#define IN2_SYSTEMB_COUNTER_RATE_H_

#include "counter_value.h"
#include "parameters.h"

#include <sblib/eib/com_objects.h>
#include <sblib/timeout.h>

#include <cstdint>

/**
 * @brief The momentary value (power, flow) of a counting input.
 * @details The value is the impulses per hour, times the multiplier and divided by the divisor and the impulses per
 *          unit, and it is calculated every refresh time:
 *          - With impulses in the window: their number divided by the time from the last impulse before the window to
 *            the last impulse in the window. Before the second impulse after the start there is no such time and the
 *            value is 0.
 *          - Without impulses: the value falls to at most "one impulse in the time since the last one"; when the last
 *            impulse is more than 10 minutes back, it is 0 and the time reference is forgotten: the next impulse is
 *            like the first one after the start, so the value stays 0 until the second (this also keeps a pause of
 *            more than 2^32 ms from being measured wrongly).
 *          The object always holds the current value. It is sent when the value differs from the one sent last by at
 *          least the percentage of the parameters (by any change if that was 0), and by the cyclic sending of the
 *          counter. The times are differences of millis(): its overflow does not change them.
 */
class CounterRate
{
public:
    /**
     * @brief Reads the parameters of @p channel; the momentary value is off with type 0 or a wrong setting.
     * @param comObjectsInstance  the group objects
     * @param parameters          the loaded parameters
     * @param channel             the channel, from 0
     * @param object              the number of the object of the momentary value
     * @param pulsesPerUnit       the impulses per unit of the counter, not 0
     */
    void configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters, uint8_t channel, int object,
                   uint32_t pulsesPerUnit);

    /// Forgets the momentary value: it is off until configure()
    void stop();

    /// The start-up delay is over: the first window begins
    void start();

    /// The counter counted an impulse
    void impulse();

    /// Calculates the value when the window is over, call it in every loop after start(); @p canSend: it may send
    void poll(bool canSend);

    /// Sends the current value, for the cyclic sending of the counter
    void sendCurrent();

private:
    /// A rate: impulses per time, the time in milliseconds
    struct Rate
    {
        uint64_t impulses = 0;
        uint64_t intervalMs = 1;
    };

    void calculate(bool canSend);
    void store();
    [[nodiscard]] bool changedEnough() const;

    ComObjects* comObjects = nullptr;
    int momentaryObject = 0;
    CounterValue value;
    bool active = false;
    uint32_t pulses = 1;
    uint32_t multiplier = 1;
    uint32_t divisor = 1;
    uint32_t windowMs = 0;
    uint32_t changePercent = 0;
    Timeout window;
    bool hasReference = false;
    uint32_t referenceMs = 0;    //!< time of the last impulse before the window
    uint32_t lastMs = 0;         //!< time of the last impulse
    uint32_t windowImpulses = 0; //!< impulses in the window that have an impulse before them
    Rate current;
    Rate sent;
};

#endif /* IN2_SYSTEMB_COUNTER_RATE_H_ */
