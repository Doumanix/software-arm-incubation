/*
 *  switch_pair_function.h - The function "Switch" of two inputs as a pair: one input sends ON, the other one OFF.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_SWITCH_PAIR_FUNCTION_H_
#define IN2_SYSTEMB_SWITCH_PAIR_FUNCTION_H_

#include "channel_lock.h"
#include "group_control.h"
#include "input_channel.h"
#include "parameters.h"
#include "press_trigger.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief The function "Switch" of two inputs as a pair, as the ETS has loaded it.
 * @details The first input of a pair is an even channel with the setting 25, the second input is the next channel with
 *          the setting 26. Both use the parameters, the objects and the lock of the first channel. The octets that
 *          name what an input sends hold 0 (OFF) or 1 (ON), the code is the value. If one of them holds another value,
 *          the pair stays silent: "Send values" as a pair (ValueFunction) uses the same settings with the types of a
 *          value. An incomplete pair stays silent.
 *
 *          A contact change that the parameters name sends the value of the input on object 0. The additional object
 *          (object 2) sends a second value on the same contact change, only if the time octets are 8001h or 8000h; any
 *          other time belongs to the group control (GroupControl): then object 0 sends as here. The
 *          octet of the additional value is 0, 1 or 255 (nothing).
 *
 *          The lock object (+5, value 1: locked) stops the function: nothing is sent while the channel is locked.
 */
class SwitchPairFunction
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
                   SwitchPairFunction& neighbour);

    /// The debounced input changed
    void edge(Edge input);

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

    /// Runs the group control, call it in every loop
    void poll();

private:
    enum class Kind : uint8_t
    {
        None,  //!< not this function or a setting that is not known: the channel stays silent
        First, //!< the first input of a pair
        Second //!< the second input of a pair
    };

    [[nodiscard]] static Kind kindOf(const ApplicationParameters& parameters, uint8_t channel);
    [[nodiscard]] bool configureValues(const ApplicationParameters& parameters, uint8_t channel);
    void configureAdditional(const ApplicationParameters& parameters, uint8_t channel);
    void configureGroup(const ApplicationParameters& parameters, uint8_t channel);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Kind kind = Kind::None;
    PressTrigger trigger;         //!< the contact change that sends
    uint8_t value = 0;            //!< sent on object 0
    bool sendsAdditional = false; //!< the additional object sends
    uint8_t additionalValue = 0;  //!< sent on object 2
    GroupControl group; //!< the group "long" and "extra long"
    ChannelLock lock;
    SwitchPairFunction* lockHolder = nullptr; //!< the function whose lock object counts: this, or the first of a pair
};

#endif /* IN2_SYSTEMB_SWITCH_PAIR_FUNCTION_H_ */
