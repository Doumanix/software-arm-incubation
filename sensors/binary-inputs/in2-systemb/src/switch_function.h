/*
 *  switch_function.h - The function "Switch" of an input: switching and toggling.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_SWITCH_FUNCTION_H_
#define IN2_SYSTEMB_SWITCH_FUNCTION_H_

#include "input_channel.h"
#include "parameters.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief The function "Switch" of one input, as the ETS has loaded it.
 * @details The function evaluates the octets of the parameter segment, not the selection of the ETS. A channel that is
 *          set to another function, or to a setting this class does not know, stays silent.
 *
 *          Objects of the channel (numbers relative to its first object): 0 switch or toggle, 1 status for toggling,
 *          2 additional object, 5 lock object.
 */
class SwitchFunction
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
     * @param readStatus  request the status object of a toggling input from the bus
     */
    void start(bool readStatus);

    /// The debounced input changed
    void edge(Edge input);

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    enum class Kind : uint8_t
    {
        None,   //!< not this function or a setting that is not known: the channel stays silent
        Switch, //!< sends a fixed value
        Toggle  //!< sends the opposite of the state
    };

    /// What the additional object sends
    enum class Additional : uint8_t
    {
        None,
        SameValue, //!< the value of the object that is switched or toggled
        Inverted,  //!< the opposite of that value
        Fixed      //!< a value of the parameters
    };

    void configureSingleEdge(const ApplicationParameters& parameters, uint8_t channel);
    void configureBothEdges(const ApplicationParameters& parameters, uint8_t channel);
    void send(bool value);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Kind kind = Kind::None;
    bool onClosing = false; //!< the closing contact triggers
    bool onOpening = false; //!< the opening contact triggers
    bool switchValue = false;
    bool toggleState = false;
    Additional additional = Additional::None;
    bool additionalValue = false;
};

#endif /* IN2_SYSTEMB_SWITCH_FUNCTION_H_ */
