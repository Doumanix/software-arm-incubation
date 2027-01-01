/*
 *  sequence_function.cpp - The function "Sequence" of an input: one keypress sends up to four values one after another.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "sequence_function.h"

namespace
{
    // Octets of the parameters of a channel: the type of the value of step n is at FIRST_TYPE_OFFSET + n and its field
    // at FIRST_VALUE_OFFSET + n * VALUE_STRIDE; the 16 bit delays (seconds) of the steps are in no regular order
    constexpr uint32_t FIRST_TYPE_OFFSET = 20;
    constexpr uint32_t FIRST_VALUE_OFFSET = 4;
    constexpr uint32_t VALUE_STRIDE = 4;
    constexpr uint32_t DELAY_OFFSETS[SequenceFunction::STEP_COUNT] = {40, 42, 28, 26};

    constexpr uint32_t TRIGGER_OFFSET = 38; //!< the contact change that starts the sequence

    constexpr uint8_t MAIN_TYPE_SEQUENCE = 0;
    constexpr uint8_t SUB_TYPE_SEQUENCE = 6;
    constexpr uint8_t TRIGGER_BOTH = 2;

    constexpr uint8_t OBJECT_LOCK = 5; //!< object of the channel
} // namespace

void SequenceFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                                 const uint8_t channel)
{
    comObjects = &comObjectsInstance;
    firstObject = channel * OBJECTS_PER_CHANNEL;
    active = false;
    bothEdges = false;
    lock.reset();
    stopSequence();
    for (ValueField& value: values)
    {
        value.clear();
    }

    if ((parameters.channelOctet(channel, CHANNEL_MAIN_TYPE_OFFSET) != MAIN_TYPE_SEQUENCE) ||
        (parameters.channelOctet(channel, CHANNEL_SUB_TYPE_OFFSET) != SUB_TYPE_SEQUENCE) ||
        !configureTrigger(parameters, channel))
    {
        return;
    }

    for (uint8_t step = 0; step < STEP_COUNT; step++)
    {
        values[step].configure(parameters, channel, FIRST_TYPE_OFFSET + step, FIRST_VALUE_OFFSET + step * VALUE_STRIDE);
        delaysMs[step] = parameters.channelWord(channel, DELAY_OFFSETS[step]) * MILLISECONDS_PER_SECOND;
        active = active || values[step].valid();
    }
}

bool SequenceFunction::configureTrigger(const ApplicationParameters& parameters, const uint8_t channel)
{
    bothEdges = parameters.channelOctet(channel, TRIGGER_OFFSET) == TRIGGER_BOTH;
    return bothEdges || trigger.configure(parameters, channel);
}

bool SequenceFunction::triggers(const Edge input) const
{
    return (bothEdges && (input != Edge::None)) || trigger.pressing(input);
}

void SequenceFunction::stopSequence()
{
    nextStep = STEP_COUNT;
    waiting = false;
    delay.stop();
}

void SequenceFunction::edge(const Edge input)
{
    if (!active || lock.locked() || !triggers(input))
    {
        return;
    }

    // The sequence begins again, the steps of the run before that are not sent yet are dropped
    stopSequence();
    nextStep = 0;
    sendDueSteps();
}

void SequenceFunction::poll()
{
    if (!waiting || !delay.expired())
    {
        return;
    }

    waiting = false;
    values[nextStep - 1].send(*comObjects, firstObject + (nextStep - 1));
    sendDueSteps();
}

void SequenceFunction::sendDueSteps()
{
    while (nextStep < STEP_COUNT)
    {
        const uint8_t step = nextStep;
        nextStep++;
        if (!values[step].valid())
        {
            continue; // not active: skipped with its delay
        }
        if (delaysMs[step] != 0)
        {
            waiting = true;
            delay.start(delaysMs[step]);
            return;
        }
        values[step].send(*comObjects, firstObject + step);
    }
}

void SequenceFunction::objectUpdated(const uint8_t channelObject)
{
    if (!active || (channelObject != OBJECT_LOCK))
    {
        return;
    }
    if (lock.set(comObjects->objectRead(firstObject + OBJECT_LOCK) != 0) && lock.locked())
    {
        stopSequence();
    }
}
