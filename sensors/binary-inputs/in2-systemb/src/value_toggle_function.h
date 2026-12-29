/*
 *  value_toggle_function.h - The function "Values", subfunction "Toggle values" and scenes, of one input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_VALUE_TOGGLE_FUNCTION_H_
#define IN2_SYSTEMB_VALUE_TOGGLE_FUNCTION_H_

#include "channel_lock.h"
#include "input_channel.h"
#include "long_keypress.h"
#include "parameters.h"
#include "press_trigger.h"
#include "toggle_value_list.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief The function "Values", subfunction "Toggle values", of one input, as the ETS has loaded it.
 * @details Every keypress sends the next value of a list of two to four values on object 0 (ToggleValueList). The
 *          first keypress after the start sends the first value. A type with a status object (1 octet, DPT 9, DPT 7)
 *          follows it: an object value that equals one of the values sets the place, any other value makes it unknown.
 *
 *          Without the long keypress (setting 1) the key acts when the contact makes it pressed. With the long keypress
 *          (setting 3) a short keypress acts when the key is released, a long keypress when the time of the octets at
 *          offset 36 has passed; the release afterwards sends nothing. The action of the long keypress is the octet at
 *          offset 23: one of the values, the first or the last value by turns, the value 0, the values ON and OFF on
 *          object 2 or, for scenes, saving the last scene.
 *
 *          The lock object (+5, value 1: locked) stops the function: nothing is sent while the channel is locked, a key
 *          that is held counts as released and acts after it is pressed again. The status object is followed while
 *          locked. A key that is held at the start does nothing.
 */
class ValueToggleFunction
{
public:
    /**
     * @brief Reads the parameters of @p channel.
     * @param comObjects  the group objects of the device
     * @param parameters  the loaded parameters
     * @param channel     the channel, from 0
     */
    void configure(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t channel);

    /// The application starts: requests the status object if @p readStatus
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
        None,       //!< not this function or a setting that is not known: the channel stays silent
        Short,      //!< the key acts when it is pressed
        ShortOrLong //!< a short keypress acts when it is released, a long keypress when the time has passed
    };

    void press();
    void release();
    void sendLongAction();
    void send(const ValueField& value);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Kind kind = Kind::None;
    uint8_t longAction = 0; //!< the octet of the action of the long keypress
    PressTrigger trigger;
    ToggleValueList values;
    LongKeypress key;
    ChannelLock lock;
};

#endif /* IN2_SYSTEMB_VALUE_TOGGLE_FUNCTION_H_ */
