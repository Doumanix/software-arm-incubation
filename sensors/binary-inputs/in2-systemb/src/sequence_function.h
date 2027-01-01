/*
 *  sequence_function.h - The function "Sequence" of an input: one keypress sends up to four values one after another.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_SEQUENCE_FUNCTION_H_
#define IN2_SYSTEMB_SEQUENCE_FUNCTION_H_

#include "channel_lock.h"
#include "input_channel.h"
#include "parameters.h"
#include "press_trigger.h"
#include "value_field.h"

#include <sblib/eib/com_objects.h>
#include <sblib/timeout.h>

#include <cstdint>

/**
 * @brief The function "Sequence" of one input: the value of every step goes on the object of the step.
 * @details The steps are the objects 0 to 3 of the channel. A step without a type of a value is not active and is
 *          skipped with its delay. The delay of a step counts from the telegram of the step before that is active, for
 *          the first one from the contact change that starts the sequence; a delay of 0 sends at once, in the same
 *          pass of the main loop and in the order of the steps. A contact change that starts the sequence while it
 *          runs begins it again. The lock object (object 5, 1 locks) ends a sequence that runs, and while the channel
 *          is locked the contact changes do nothing. The channel stays silent without an active step and with a
 *          setting of the contact change that is not known.
 */
class SequenceFunction
{
public:
    /// The number of steps of a sequence
    static constexpr uint8_t STEP_COUNT = 4;

    /**
     * @brief Reads the parameters of @p channel and ends a sequence that runs.
     * @param comObjectsInstance  the group objects of the device
     * @param parameters  the loaded parameters
     * @param channel     the channel, from 0
     */
    void configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters, uint8_t channel);

    /// The debounced input changed
    void edge(Edge input);

    /// Sends the step that is due, call it in every loop
    void poll();

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    [[nodiscard]] bool configureTrigger(const ApplicationParameters& parameters, uint8_t channel);
    [[nodiscard]] bool triggers(Edge input) const;
    void stopSequence();
    void sendDueSteps();

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    bool active = false;    //!< the function of the channel is this one and it has an active step
    bool bothEdges = false; //!< the contact change that starts the sequence is closing and opening
    PressTrigger trigger;   //!< the contact change that starts the sequence, if it is only one
    ValueField values[STEP_COUNT];
    uint32_t delaysMs[STEP_COUNT] = {};
    uint8_t nextStep = STEP_COUNT; //!< the step that is looked at next, STEP_COUNT: the sequence is over
    bool waiting = false;          //!< the step before nextStep waits for its delay
    Timeout delay;
    ChannelLock lock;
};

#endif /* IN2_SYSTEMB_SEQUENCE_FUNCTION_H_ */
