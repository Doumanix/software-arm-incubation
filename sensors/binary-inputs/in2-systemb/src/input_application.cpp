/*
 *  input_application.cpp - Application of the two input device: start-up, parameters and the object "In operation".
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "input_application.h"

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
    stop();
}

void InputApplication::stop()
{
    configured = false;
    started = false;
    startupDelay.stop();
    operationCycle.stop();
}

void InputApplication::loop()
{
    if (!configureOnce())
    {
        return;
    }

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
    sendInOperation();
}

void InputApplication::sendInOperation()
{
    bcu.comObjects->objectWrite(OBJECT_IN_OPERATION, IN_OPERATION_VALUE);
    operationCycle.start(operationCycleMs);
}
