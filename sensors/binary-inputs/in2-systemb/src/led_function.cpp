/*
 *  led_function.cpp - The function "LED output" of an input: the pin drives an LED that shows a 1 bit object.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "led_function.h"

#include <sblib/digital_pin.h>

namespace
{
    // Octets of the parameters of a channel. The function is chosen by two octets: the octet 0 is 0 with every other
    // function, the octet 1 (main type) 255 alone is a channel without function
    constexpr uint32_t SELECTION_OFFSET = 0;
    constexpr uint8_t SELECTION_LED = 1;
    constexpr uint8_t MAIN_TYPE_LED = 255;
    constexpr uint32_t ACTIVE_AT_OFFSET = 4;  //!< "Output active at"
    constexpr uint32_t BEHAVIOUR_OFFSET = 8;  //!< "LED behaviour"
    constexpr uint32_t UNDEFINED_OFFSET = 12; //!< "Behaviour on undefined object state"

    constexpr uint8_t ACTIVE_AT_ONE = 0;
    constexpr uint8_t ACTIVE_AT_ZERO = 1;
    constexpr uint8_t BEHAVIOUR_STEADY = 0;
    constexpr uint8_t BEHAVIOUR_BLINK = 1;
    constexpr uint8_t BEHAVIOUR_PULSE = 2;
    constexpr uint8_t UNDEFINED_OFF = 0;
    constexpr uint8_t UNDEFINED_PULSE = 1;

    constexpr uint8_t OBJECT_LED = 0; //!< object of the channel

    constexpr uint32_t BLINK_HALF_PERIOD_MS = 500; //!< the time the LED is on and the time it is off (assumption)
    constexpr uint32_t PULSE_MS = 500;
    constexpr uint32_t UNDEFINED_PULSE_MS = 50;    //!< assumption
    constexpr uint32_t UNDEFINED_PERIOD_MS = 2000; //!< from one pulse to the next (assumption)
    constexpr uint32_t UNDEFINED_PAUSE_MS = UNDEFINED_PERIOD_MS - UNDEFINED_PULSE_MS;
} // namespace

void LedFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                            const uint8_t channel, const int ledPin)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    pin = ledPin;
    valid = false;
    startPhase(Phase::Idle, 0);

    isSelected = (parameters.channelOctet(channel, SELECTION_OFFSET) == SELECTION_LED) &&
                 (parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) == MAIN_TYPE_LED);
    if (!isSelected)
    {
        outputPin = false; // the input of the channel takes the pin
        return;
    }

    valid = readSettings(parameters, channel) && (comObjects->objectType(firstObject) == BIT_1);

    // The level is set before the pin becomes an output: the LED does not light up
    digitalWrite(pin, false);
    pinMode(pin, OUTPUT);
    outputPin = true;

    if (valid && undefinedPulse)
    {
        light(true);
        startPhase(Phase::UndefinedOn, UNDEFINED_PULSE_MS);
    }
}

bool LedFunction::readSettings(const ApplicationParameters& parameters, const uint8_t channel)
{
    const uint8_t activeAt = parameters.channelOctet(channel, ACTIVE_AT_OFFSET);
    const uint8_t undefinedCode = parameters.channelOctet(channel, UNDEFINED_OFFSET);
    behaviour = parameters.channelOctet(channel, BEHAVIOUR_OFFSET);
    activeAtOne = activeAt == ACTIVE_AT_ONE;
    undefinedPulse = undefinedCode == UNDEFINED_PULSE;

    const bool activeAtKnown = (activeAt == ACTIVE_AT_ONE) || (activeAt == ACTIVE_AT_ZERO);
    const bool behaviourKnown =
            (behaviour == BEHAVIOUR_STEADY) || (behaviour == BEHAVIOUR_BLINK) || (behaviour == BEHAVIOUR_PULSE);
    const bool undefinedKnown = (undefinedCode == UNDEFINED_OFF) || (undefinedCode == UNDEFINED_PULSE);
    return activeAtKnown && behaviourKnown && undefinedKnown;
}

void LedFunction::begin()
{
    isSelected = false;
    outputPin = false;
    valid = false;
    startPhase(Phase::Idle, 0);
}

void LedFunction::stop()
{
    startPhase(Phase::Idle, 0);
    if (outputPin)
    {
        light(false);
    }
}

void LedFunction::poll()
{
    if (!valid || !phaseTimer.expired())
    {
        return;
    }

    switch (phase)
    {
        case Phase::UndefinedOn:
            light(false);
            startPhase(Phase::UndefinedOff, UNDEFINED_PAUSE_MS);
            break;
        case Phase::UndefinedOff:
            light(true);
            startPhase(Phase::UndefinedOn, UNDEFINED_PULSE_MS);
            break;
        case Phase::BlinkOn:
            light(false);
            startPhase(Phase::BlinkOff, BLINK_HALF_PERIOD_MS);
            break;
        case Phase::BlinkOff:
            light(true);
            startPhase(Phase::BlinkOn, BLINK_HALF_PERIOD_MS);
            break;
        case Phase::PulseOn:
            light(false);
            startPhase(Phase::Idle, 0);
            break;
        case Phase::Idle:
            break;
    }
}

void LedFunction::objectUpdated(const uint8_t channelObject)
{
    if (!valid || (channelObject != OBJECT_LED))
    {
        return;
    }

    // The first telegram ends the short pulses of the undefined state, whatever its value
    const bool valueOne = comObjects->objectRead(firstObject) != 0;
    const bool driven = valueOne == activeAtOne;
    if (behaviour == BEHAVIOUR_BLINK)
    {
        followBlink(driven);
    }
    else if (behaviour == BEHAVIOUR_PULSE)
    {
        followPulse(driven);
    }
    else
    {
        startPhase(Phase::Idle, 0);
        light(driven);
    }
}

void LedFunction::followBlink(const bool driven)
{
    const bool blinking = (phase == Phase::BlinkOn) || (phase == Phase::BlinkOff);
    if (driven && blinking)
    {
        return; // the same state does not disturb the rhythm
    }
    if (driven)
    {
        light(true);
        startPhase(Phase::BlinkOn, BLINK_HALF_PERIOD_MS);
        return;
    }
    light(false);
    startPhase(Phase::Idle, 0);
}

void LedFunction::followPulse(const bool driven)
{
    light(driven);
    if (driven)
    {
        startPhase(Phase::PulseOn, PULSE_MS); // every telegram that drives the LED starts the pulse again
        return;
    }
    startPhase(Phase::Idle, 0);
}

void LedFunction::startPhase(const Phase newPhase, const uint32_t durationMs)
{
    phase = newPhase;
    phaseTimer.start(durationMs); // 0 stops it
}

void LedFunction::light(const bool on)
{
    digitalWrite(pin, on);
}
