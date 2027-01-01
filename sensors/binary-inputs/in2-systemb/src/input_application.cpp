/*
 *  input_application.cpp - Application of the input device: start-up, inputs and the object "In operation".
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "input_application.h"

#include "counter_journal.h"

#if !defined(SBLIB_BUS_SEND_RESULT)
#   error "in2-systemb: the sblib must be built with SBLIB_BUS_SEND_RESULT (Bus::idle())"
#endif

namespace
{
    constexpr unsigned int IN_OPERATION_VALUE = 1; //!< the object "In operation" is sent with the value 1
} // namespace

InputApplication::InputApplication(SYSTEMB& bcuInstance) :
    bcu(bcuInstance),
    parameters(bcuInstance)
{}

void InputApplication::begin()
{
    for (LedFunction& led: leds)
    {
        led.begin(); // a reset made the pins inputs
    }
    stop();
    counterBackup.begin(counterJournalRegion());
    bcu.setUsrCallback(this);
}

void InputApplication::Notify(const UsrCallbackType type)
{
    if (type == UsrCallbackType::reset)
    {
        counterBackup.saveNow(); // a failure does not stop the restart
    }
}

void InputApplication::stop()
{
    configured = false;
    started = false;
    startupDelay.stop();
    operationCycle.stop();
    for (LedFunction& led: leds)
    {
        led.stop(); // the LEDs are off and their objects have no value
    }
}

void InputApplication::loop()
{
    if (!configureOnce())
    {
        return;
    }

    pollInputs();
    routeUpdatedObjects();
    pollLeds(); // the start-up delay does not hold the LEDs back
    saveCounters();

    if (!startOnce())
    {
        return;
    }

    if (operationCycle.expired())
    {
        sendInOperation();
    }
}

bool InputApplication::configureOnce()
{
    if (configured)
    {
        return true;
    }
    if (!parameters.refresh())
    {
        return false;
    }
    configure();
    return true;
}

bool InputApplication::startOnce()
{
    if (started)
    {
        return true;
    }
    if (!startupDelay.expired())
    {
        return false;
    }
    start();
    return true;
}

void InputApplication::configure()
{
    configured = true;
    readToggleStatus = ApplicationParameters::bitSet(parameters.octet(START_OPTIONS_OFFSET), READ_TOGGLE_STATUS_Pos);
    readLogicInputs = ApplicationParameters::bitSet(parameters.octet(START_OPTIONS_OFFSET), READ_LOGIC_INPUTS_Pos);
    for (uint8_t channel = 0; channel < CHANNEL_COUNT; channel++)
    {
        counters[channel].configure(*bcu.comObjects, parameters, channel, counterBackup);
        leds[channel].configure(*bcu.comObjects, parameters, channel, INPUT_PINS[channel]);
        if (!leds[channel].selected())
        {
            inputs[channel].begin(INPUT_PINS[channel],
                                  counters[channel].debounceTime(parameters.octet(DEBOUNCE_TIME_OFFSET)));
        }
        switches[channel].configure(*bcu.comObjects, parameters, channel);
        const uint8_t partner = pairPartner(channel);
        dimmers[channel].configure(*bcu.comObjects, parameters, channel, dimmers[partner]);
        dimSteps[channel].configure(*bcu.comObjects, parameters, channel);
        blinds[channel].configure(*bcu.comObjects, parameters, channel, blinds[partner]);
        scenes[channel].configure(*bcu.comObjects, parameters, channel);
        sequences[channel].configure(*bcu.comObjects, parameters, channel);
        shortLongs[channel].configure(*bcu.comObjects, parameters, channel, shortLongs[partner]);
        switchPairs[channel].configure(*bcu.comObjects, parameters, channel, switchPairs[partner]);
        taps[channel].configure(*bcu.comObjects, parameters, channel);
        values[channel].configure(*bcu.comObjects, parameters, channel, values[partner]);
        valueStates[channel].configure(*bcu.comObjects, parameters, channel);
        valueToggles[channel].configure(*bcu.comObjects, parameters, channel, valueToggles[partner]);
        valueShifts[channel].configure(*bcu.comObjects, parameters, channel, valueShifts[partner]);
    }
    for (uint8_t logic = 0; logic < LOGIC_COUNT; logic++)
    {
        logics[logic].configure(*bcu.comObjects, parameters, logic);
    }
    operationCycleMs = parameters.word(OPERATION_CYCLE_OFFSET) * MILLISECONDS_PER_MINUTE;
    startupDelay.start(parameters.word(STARTUP_DELAY_OFFSET) * MILLISECONDS_PER_SECOND);
    if (startupDelay.stopped())
    {
        start(); // no start-up delay
    }
}

void InputApplication::start()
{
    started = true;
    for (uint8_t channel = 0; channel < CHANNEL_COUNT; channel++)
    {
        switches[channel].start(readToggleStatus, contactClosed(channel));
        dimmers[channel].start(readToggleStatus);
        dimSteps[channel].start(readToggleStatus);
        blinds[channel].start(readToggleStatus);
        shortLongs[channel].start(readToggleStatus);
        valueStates[channel].start(contactClosed(channel));
        valueToggles[channel].start(readToggleStatus);
        counters[channel].start();
        valueShifts[channel].start(readToggleStatus);
    }
    ContactStates closed;
    readContacts(closed);
    for (uint8_t logic = 0; logic < LOGIC_COUNT; logic++)
    {
        logics[logic].start(closed);
        if (readLogicInputs)
        {
            logics[logic].requestInputs();
        }
    }
    sendInOperation();
}

Edge InputApplication::pollInput(const uint8_t channel)
{
    if (leds[channel].selected())
    {
        return Edge::None; // an LED output has no contact
    }
    return inputs[channel].poll();
}

bool InputApplication::contactClosed(const uint8_t channel) const
{
    return !leds[channel].selected() && inputs[channel].closed();
}

void InputApplication::pollLeds()
{
    for (LedFunction& led: leds)
    {
        led.poll();
    }
}

void InputApplication::readContacts(ContactStates& closed) const
{
    for (uint8_t channel = 0; channel < CHANNEL_COUNT; channel++)
    {
        closed[channel] = contactClosed(channel);
    }
}

void InputApplication::pollInputs()
{
    // The state of the inputs is followed during the start-up delay, its changes are not sent
    ContactStates changed = {};
    for (uint8_t channel = 0; channel < CHANNEL_COUNT; channel++)
    {
        const Edge edge = pollInput(channel);
        changed[channel] = edge != Edge::None;
        counters[channel].edge(edge); // counts from the start of the parameters, also in the start-up delay
        if (started)
        {
            switches[channel].edge(edge);
            switches[channel].poll();
            dimmers[channel].poll(); // before edge(): a key that is released stops the dimming in the next pass
            dimmers[channel].edge(edge);
            counters[channel].poll();
            dimSteps[channel].poll(); // before edge(), like the dimming
            dimSteps[channel].edge(edge);
            blinds[channel].poll();
            blinds[channel].edge(edge);
            scenes[channel].poll(); // before edge(), like the dimming
            scenes[channel].edge(edge);
            sequences[channel].poll(); // before edge(), a due step goes out before a new run begins
            sequences[channel].edge(edge);
            shortLongs[channel].poll(); // before edge(), like the scenes
            shortLongs[channel].edge(edge);
            switchPairs[channel].poll(); // before edge(), like the scenes
            switchPairs[channel].edge(edge);
            taps[channel].poll(); // before edge(), like the scenes
            taps[channel].edge(edge);
            values[channel].poll(); // before edge(), like the scenes
            values[channel].edge(edge);
            valueToggles[channel].poll(); // before edge(), like the scenes
            valueToggles[channel].edge(edge);
            valueShifts[channel].poll(); // before edge(), like the toggling of values
            valueShifts[channel].edge(edge);
            valueStates[channel].edge(edge);
            valueStates[channel].poll();
        }
    }
    if (started)
    {
        evaluateLogics(changed);
    }
}

void InputApplication::routeUpdatedObjects()
{
    int object = bcu.comObjects->nextUpdatedObject();
    while (object != INVALID_OBJECT_NUMBER)
    {
        const int channel = object / OBJECTS_PER_CHANNEL;
        if (channel < CHANNEL_COUNT)
        {
            const uint8_t channelObject = static_cast<uint8_t>(object % OBJECTS_PER_CHANNEL);
            switches[channel].objectUpdated(channelObject);
            dimmers[channel].objectUpdated(channelObject);
            dimSteps[channel].objectUpdated(channelObject);
            blinds[channel].objectUpdated(channelObject);
            counters[channel].objectUpdated(channelObject);
            scenes[channel].objectUpdated(channelObject);
            sequences[channel].objectUpdated(channelObject);
            shortLongs[channel].objectUpdated(channelObject);
            switchPairs[channel].objectUpdated(channelObject);
            taps[channel].objectUpdated(channelObject);
            values[channel].objectUpdated(channelObject);
            valueStates[channel].objectUpdated(channelObject);
            valueToggles[channel].objectUpdated(channelObject);
            valueShifts[channel].objectUpdated(channelObject);
            leds[channel].objectUpdated(channelObject);
        }
        routeLogicObject(object);
        object = bcu.comObjects->nextUpdatedObject();
    }
}

void InputApplication::evaluateLogics(const ContactStates& changed)
{
    ContactStates closed;
    readContacts(closed);
    for (uint8_t logic = 0; logic < LOGIC_COUNT; logic++)
    {
        logics[logic].contactsChanged(closed, changed); // one evaluation for all contacts that changed
    }
}

void InputApplication::routeLogicObject(const int object)
{
    const int logicObject = object - OBJECT_LOGIC_FIRST;
    if ((logicObject < 0) || (logicObject >= LOGIC_COUNT * OBJECTS_PER_LOGIC))
    {
        return;
    }
    logics[logicObject / OBJECTS_PER_LOGIC].objectUpdated(static_cast<uint8_t>(logicObject % OBJECTS_PER_LOGIC));
}

void InputApplication::sendInOperation()
{
    bcu.comObjects->objectWrite(OBJECT_IN_OPERATION, IN_OPERATION_VALUE);
    operationCycle.start(operationCycleMs);
}

void InputApplication::saveCounters()
{
    const bool busQuiet = bcu.bus->idle() && !bcu.directConnection();
    if (!counterBackup.poll(busQuiet))
    {
        return;
    }
    // Like the flash of the user EEPROM in BcuDefault::flushUserMemory(): the erase blocks the interrupts for about
    // 36 ms, so the bus is paused. Nothing else pauses it for longer in this loop, so resume() ends only this pause.
    bcu.bus->pause();
    counterBackup.step();
    bcu.bus->resume();
}
