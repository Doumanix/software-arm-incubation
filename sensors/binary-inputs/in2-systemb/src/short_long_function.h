/*
 *  short_long_function.h - The function "Switch/Send values short/long" of an input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_SHORT_LONG_FUNCTION_H_
#define IN2_SYSTEMB_SHORT_LONG_FUNCTION_H_

#include "channel_lock.h"
#include "input_channel.h"
#include "key_action.h"
#include "key_stages.h"
#include "parameters.h"
#include "press_trigger.h"

#include <sblib/eib/com_objects.h>
#include <cstdint>

/**
 * @brief The function "Switch/Send values short/long" of one input, as the ETS has loaded it.
 * @details The function evaluates the octets of the parameter segment, not the selection of the ETS (see
 *          ShortLongSetting for the inputs that belong to it). A channel that is set to another function, or to a
 *          setting this class does not know, stays silent.
 *
 *          The key is the contact after the contact change at offset 38 (closing or opening, any other value stays
 *          silent). A short keypress sends its action on object 0, a long keypress, held for the time at offset 30,
 *          sends its own action on object 2 once. The actions are named by codes (KeyAction); toggling has a state
 *          of its own for each, with the status objects 1 and 3. With the setting "do not send the short button" a
 *          short keypress acts when the key is released and a keypress that became long sends nothing then. With the
 *          setting "send the short button" it acts when the key is pressed and the long keypress comes in addition.
 *          If the long action is "nothing", a keypress that is held longer than the time sends nothing in the first
 *          setting.
 *
 *          The lock object (+5, value 1: locked) stops the function: nothing is sent, a key that is held counts as
 *          released and acts only after it is pressed again. The status objects are followed while locked.
 */
class ShortLongFunction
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
     * @param readStatus  request the status objects of toggling from the bus
     */
    void start(bool readStatus);

    /// The debounced input changed
    void edge(Edge input);

    /// Runs the time of the long keypress, call it in every loop
    void poll();

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    void press();
    void release();
    void setLocked(bool newLocked);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    bool active = false;         //!< the channel has this function and a setting that is known
    bool shortOnRelease = false; //!< the short keypress sends when the key is released
    bool longDone = false;       //!< the long keypress has passed, the release sends nothing
    PressTrigger trigger;
    KeyStages stages;
    KeyAction shortAction;
    KeyAction longAction;
    ChannelLock lock;
};

#endif /* IN2_SYSTEMB_SHORT_LONG_FUNCTION_H_ */
