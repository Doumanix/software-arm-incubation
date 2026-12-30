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
#include "group_control.h"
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
 *          A contact change that the parameters name (closing, opening or, for one input, both) sends the value of the
 *          input on object 0. The value goes on the bus as it is stored (ValueField). With the additional object
 *          (object 2) the same contact change sends a second value, with a type of its own. The additional object
 *          needs the time octets 8000h (8001h or 8000h for a pair); any other time belongs to the group control and to
 *          the function "Push button short and long" (GroupControl, ShortLongFunction): then object 0 sends as here.
 *
 *          Two inputs form a pair when the first of them is an even channel with the setting "first input" and the
 *          next channel has the setting "second input". Both inputs use the parameters of the first channel: the
 *          contact change, the time and the values, the first input its own value and the second input the value that
 *          the first channel keeps for it. They use the objects and the lock of the first channel, each input sends
 *          its own value on them. An incomplete pair stays silent. An input whose value has no type of a value sends
 *          nothing, the other input of the pair is not affected.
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
     * @param neighbour   the function of the other channel of the pair @p channel could belong to
     */
    void configure(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t channel,
                   ValueFunction& neighbour);

    /// The debounced input changed
    void edge(Edge input);

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

    /// Runs the group control, call it in every loop
    void poll();

private:
    enum class Kind : uint8_t
    {
        None,      //!< not this function or a setting that is not known: the channel stays silent
        Single,    //!< one input
        PairFirst, //!< the first input of a pair
        PairSecond //!< the second input of a pair
    };

    [[nodiscard]] static Kind kindOf(const ApplicationParameters& parameters, uint8_t channel);
    [[nodiscard]] bool configureTrigger(const ApplicationParameters& parameters, uint8_t channel);
    void configureValues(const ApplicationParameters& parameters, uint8_t channel);
    void configureGroup(const ApplicationParameters& parameters, uint8_t channel);
    [[nodiscard]] bool isPair() const;

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Kind kind = Kind::None;
    bool onClosing = false; //!< the closing contact sends
    bool onOpening = false; //!< the opening contact sends
    ValueField value;       //!< sent on object 0
    ValueField additional;  //!< sent on object 2
    GroupControl group; //!< the group "long" and "extra long"
    ChannelLock lock;
    ValueFunction* lockHolder = nullptr; //!< the function whose lock object counts: this, or the first of a pair
};

#endif /* IN2_SYSTEMB_VALUE_FUNCTION_H_ */
