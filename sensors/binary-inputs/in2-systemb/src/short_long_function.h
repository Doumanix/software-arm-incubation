/*
 *  short_long_function.h - The function "Switch/Send values short/long": one input, or two inputs as a pair.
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
 * @brief The function "Switch/Send values short/long" of one input or a pair, as the ETS has loaded it.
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
 *          If the long action is "nothing" (code 255), the time does not matter in the first setting: the short
 *          keypress sends when the key is released, however long it was held. A pair does this only if neither input
 *          has a long action; if one has, an input without it sends nothing after a keypress that is too long. Any
 *          other code that sends nothing (unknown, or a value that does not fit the object) acts as a long action.
 *
 *          Two inputs form a pair when the first of them is an even channel and the next channel has the matching
 *          setting of the same kind. Both use the parameters, the objects and the lock of the first channel; the
 *          first input has the actions at the offsets 20 and 23 (values at 4 and 16), the second input those at 21
 *          and 22 (values at 8 and 12). Each input has its own time, the inputs of a pair toggle the same states.
 *          An incomplete pair stays silent.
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
     * @param neighbour   the function of the other channel of the pair @p channel could belong to
     */
    void configure(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t channel,
                   ShortLongFunction& neighbour);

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
    enum class Kind : uint8_t
    {
        None,   //!< not this function or a setting that is not known: the channel stays silent
        Single, //!< one input
        First,  //!< the first input of a pair
        Second  //!< the second input of a pair
    };

    [[nodiscard]] static Kind kindOf(const ApplicationParameters& parameters, uint8_t channel, uint8_t subType);
    [[nodiscard]] bool hasLongAction(const ApplicationParameters& parameters, uint8_t parameterChannel) const;
    void configureActions(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t parameterChannel);
    void press();
    void release();
    void abortKey();
    void setLocked(bool newLocked);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Kind kind = Kind::None;
    bool shortOnRelease = false; //!< the short keypress sends when the key is released
    bool longIgnored = false;    //!< no long action is set: the time does not end the short keypress
    bool longDone = false;       //!< the long keypress has passed, the release sends nothing
    PressTrigger trigger;
    KeyStages stages;
    KeyAction shortAction;
    KeyAction longAction;
    ChannelLock lock;
    ShortLongFunction* neighbour = nullptr;  //!< the other input of the pair, nullptr for one input
    ShortLongFunction* lockHolder = nullptr; //!< the function whose lock object counts: this, or the first of a pair
};

#endif /* IN2_SYSTEMB_SHORT_LONG_FUNCTION_H_ */
