/*
 *  value_toggle_function.h - The function "Values", subfunction "Toggle values" and scenes, one input or a pair.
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
 * @brief The function "Values", subfunction "Toggle values", of one input or of two inputs as a pair.
 * @details The values are a list of two to four values on object 0 (ToggleValueList). The first keypress after the
 *          start sends the first value when the list goes forward and the last value when it goes back. A type with a
 *          status object (1 octet, DPT 9, DPT 7) follows it: an object value that equals one of the values sets the
 *          place, any other value makes it unknown.
 *
 *          One input (setting 1 without and 3 with the long keypress) sends the next value with every keypress. Two
 *          inputs form a pair when they have the settings 22 and 21 (without the long keypress) or 20 and 19 (with
 *          it), either way round: 22 and 20 send the next value, 21 and 19 the previous one. A pair uses the
 *          parameters, the objects, the lock and the place in the list of the first channel; the time for the long
 *          keypress is that of the first channel as well. An incomplete pair, or a pair of 22 with 19, stays silent.
 *
 *          Without the long keypress the key acts when the contact makes it pressed. With the long keypress a short
 *          keypress acts when the key is released, a long keypress when the time of the octets at offset 36 has
 *          passed; the release afterwards sends nothing. The action of the long keypress is the octet at offset 23
 *          (for the input with the setting 19 of a pair the octet at offset 22): one of the values, the first or the
 *          last value by turns, the value 0, the values ON and OFF on object 2 or, for scenes, saving the last scene.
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
     * @param neighbour   the function of the other channel of the pair @p channel could belong to
     */
    void configure(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t channel,
                   ValueToggleFunction& neighbour);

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
        None,        //!< not this function or a setting that is not known: the channel stays silent
        Single,      //!< one input, the next value
        PairNext,    //!< an input of a pair, the next value
        PairPrevious //!< an input of a pair, the previous value
    };

    [[nodiscard]] Kind kindOf(const ApplicationParameters& parameters, uint8_t channel);
    [[nodiscard]] bool isPair() const;
    /// The input works: it has a function and the list of values of its holder is valid
    [[nodiscard]] bool usable() const;
    void press();
    void release();
    void sendLongAction();
    void sendFirstOrLast();
    void setLocked(bool newLocked);
    void send(const ValueField& value);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Kind kind = Kind::None;
    bool withLong = false;  //!< a short keypress acts when the key is released, a long one after the time
    uint8_t longAction = 0; //!< the octet of the action of the long keypress
    PressTrigger trigger;
    ToggleValueList values; //!< used by the holder only
    LongKeypress key;
    ChannelLock lock;                      //!< used by the holder only
    ValueToggleFunction* holder = nullptr; //!< keeps the values and the lock: this, or the first channel of a pair
};

#endif /* IN2_SYSTEMB_VALUE_TOGGLE_FUNCTION_H_ */
