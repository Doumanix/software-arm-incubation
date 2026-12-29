/*
 *  value_state_function.h - The function "Values" of an input: send a value for the state of the contact.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_VALUE_STATE_FUNCTION_H_
#define IN2_SYSTEMB_VALUE_STATE_FUNCTION_H_

#include "channel_lock.h"
#include "contact_state_sequence.h"
#include "input_channel.h"
#include "parameters.h"
#include "value_field.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief The function "Values", subfunction "Send values by state", of one input, as the ETS has loaded it.
 * @details The function evaluates the octets of the parameter segment, not the selection of the ETS. A channel that is
 *          set to another function, or to a setting this class does not know, stays silent.
 *
 *          The closed contact sends one value and the open contact another one, both on object 0 and each with its
 *          own type (ValueField). When they are sent is the same as for sending the contact state of the function
 *          "Switch" (ContactStateSequence): send delay, cycle and the action after bus power return. The lock object
 *          (+5, value 1: locked) stops the sending as it does there when the octet for the action on the lock is 255:
 *          no action when the lock begins, the cycle goes on and repeats the state the bus knew. That octet is not
 *          read, the ETS does not offer it for this function.
 */
class ValueStateFunction : private ContactStateSender
{
public:
    /**
     * @brief Reads the parameters of @p channel.
     * @param comObjects  the group objects of the device
     * @param parameters  the loaded parameters
     * @param channel     the channel, from 0
     */
    void configure(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t channel);

    /**
     * @brief The start-up delay is over.
     * @param contactClosed  the state of the contact; sent if the parameters ask for it after bus power return
     */
    void start(bool contactClosed);

    /// The debounced input changed
    void edge(Edge input);

    /// Runs the send delay and the cycle, call it in every loop after start()
    void poll();

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    void sendContactState(bool closed) override;
    void setLocked(bool newLocked);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    bool active = false;    //!< the channel has this function and a setting this class knows
    ValueField closedValue; //!< sent when the contact is closed
    ValueField openValue;   //!< sent when the contact is open
    ContactStateSequence sequence;
    ChannelLock lock;
    bool inputClosed = false; //!< the state of the contact
};

#endif /* IN2_SYSTEMB_VALUE_STATE_FUNCTION_H_ */
