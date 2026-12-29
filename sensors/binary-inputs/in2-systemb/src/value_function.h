/*
 *  value_function.h - The function "Values" of an input: send a value when the contact changes.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_VALUE_FUNCTION_H_
#define IN2_SYSTEMB_VALUE_FUNCTION_H_

#include "channel_lock.h"
#include "input_channel.h"
#include "parameters.h"
#include "value_field.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief The function "Values", subfunction "Send values", of one input, as the ETS has loaded it.
 * @details The function evaluates the octets of the parameter segment, not the selection of the ETS. A channel that is
 *          set to another function, or to a setting this class does not know, stays silent.
 *
 *          A contact change that the parameters name (closing, opening or both) sends the value of the input on
 *          object 0. The value goes on the bus as it is stored (ValueField). With the additional object (object 2) the
 *          same contact change sends a second value, with a type of its own. The additional object needs the time
 *          octets 8000h; any other time belongs to the group control and to the function "Push button short and
 *          long", which this class does not know: then only object 0 sends.
 *
 *          The lock object (+5, value 1: locked) stops the function: nothing is sent while the channel is locked.
 */
class ValueFunction
{
public:
    /**
     * @brief Reads the parameters of @p channel.
     * @param comObjects  the group objects of the device
     * @param parameters  the loaded parameters
     * @param channel     the channel, from 0
     */
    void configure(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t channel);

    /// The debounced input changed
    void edge(Edge input);

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    [[nodiscard]] bool configureTrigger(const ApplicationParameters& parameters, uint8_t channel);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    bool active = false;    //!< the channel has this function and a setting this class knows
    bool onClosing = false; //!< the closing contact sends
    bool onOpening = false; //!< the opening contact sends
    ValueField value;       //!< sent on object 0
    ValueField additional;  //!< sent on object 2
    ChannelLock lock;
};

#endif /* IN2_SYSTEMB_VALUE_FUNCTION_H_ */
