/*
 *  counter_rate.cpp - The momentary value of a counting input: impulses per hour as a value of the object 1.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_rate.h"

#include <sblib/timer.h>

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t TYPE_OFFSET = 12;       //!< the type of the momentary value, 0: none
    constexpr uint32_t MULTIPLIER_OFFSET = 16; //!< 16 bit
    constexpr uint32_t DIVISOR_OFFSET = 18;    //!< 16 bit
    constexpr uint32_t REFRESH_OFFSET = 40;    //!< 16 bit, seconds
    constexpr uint32_t CHANGE_OFFSET = 42;     //!< percent

    constexpr uint8_t TYPE_NONE = 0;

    constexpr uint64_t MILLISECONDS_PER_HOUR = 3600000;
    constexpr uint32_t IDLE_MAX_MINUTES = 10; //!< the value is 0 when the last impulse is older
    constexpr uint32_t IDLE_MAX_MS = IDLE_MAX_MINUTES * MILLISECONDS_PER_MINUTE;
    constexpr uint64_t PERCENT = 100;
} // namespace

void CounterRate::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                            const uint8_t channel, const int object, const uint32_t pulsesPerUnit)
{
    comObjects = &comObjectsInstance;
    momentaryObject = object;
    active = false;
    window.stop();
    hasReference = false;
    windowImpulses = 0;
    current = Rate();
    sent = Rate();

    const uint8_t type = parameters.channelOctet(channel, TYPE_OFFSET);
    pulses = pulsesPerUnit;
    multiplier = parameters.channelWord(channel, MULTIPLIER_OFFSET);
    divisor = parameters.channelWord(channel, DIVISOR_OFFSET);
    windowMs = parameters.channelWord(channel, REFRESH_OFFSET) * MILLISECONDS_PER_SECOND;
    changePercent = parameters.channelOctet(channel, CHANGE_OFFSET);
    const bool complete = (multiplier != 0) && (divisor != 0) && (windowMs != 0);
    active = (type != TYPE_NONE) && value.configure(type) && complete;
    if (active)
    {
        store();
    }
}

void CounterRate::stop()
{
    active = false;
    window.stop();
}

void CounterRate::start()
{
    window.start(windowMs);
}

void CounterRate::impulse()
{
    if (!active)
    {
        return;
    }
    const uint32_t now = millis();
    if (hasReference)
    {
        windowImpulses++;
    }
    else
    {
        hasReference = true;
        referenceMs = now;
    }
    lastMs = now;
}

void CounterRate::poll(const bool canSend)
{
    if (active && window.expired())
    {
        window.start(windowMs);
        calculate(canSend);
    }
}

void CounterRate::sendCurrent()
{
    if (!active || !value.fits(*comObjects, momentaryObject))
    {
        return;
    }
    store();
    comObjects->objectWritten(momentaryObject);
    sent = current;
}

void CounterRate::calculate(const bool canSend)
{
    const uint32_t sinceLast = millis() - lastMs;
    if (windowImpulses > 0)
    {
        const uint32_t interval = lastMs - referenceMs;
        current.impulses = windowImpulses;
        current.intervalMs = interval;
        if (interval == 0)
        {
            current.intervalMs = 1; // two impulses in the same millisecond
        }
        referenceMs = lastMs;
        windowImpulses = 0;
    }
    else if (hasReference && (sinceLast > IDLE_MAX_MS))
    {
        current = Rate();
        hasReference = false; // the next impulse is like the first one after the start
    }
    else if (hasReference && (current.intervalMs < current.impulses * sinceLast))
    {
        current.impulses = 1; // the value falls to "one impulse in the time since the last one"
        current.intervalMs = sinceLast;
    }

    store();
    if (canSend && value.fits(*comObjects, momentaryObject) && changedEnough())
    {
        comObjects->objectWritten(momentaryObject);
        sent = current;
    }
}

void CounterRate::store()
{
    if (!value.fits(*comObjects, momentaryObject))
    {
        return;
    }
    const uint64_t perHour = current.impulses * MILLISECONDS_PER_HOUR;
    const uint32_t raw =
            value.raw(false, perHour, multiplier, static_cast<uint64_t>(pulses) * divisor, current.intervalMs);
    CounterValue::store(*comObjects, momentaryObject, raw);
}

bool CounterRate::changedEnough() const
{
    // |current - sent| >= percent of sent, multiplied by the two intervals so that no division is needed
    const uint64_t now = current.impulses * sent.intervalMs;
    const uint64_t before = sent.impulses * current.intervalMs;
    if (now == before)
    {
        return false;
    }
    if (sent.impulses == 0)
    {
        return true; // any change from 0
    }
    uint64_t difference = now - before;
    if (before > now)
    {
        difference = before - now;
    }
    return difference * PERCENT >= before * changePercent;
}
