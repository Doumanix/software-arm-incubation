/*
 *  tap_function.h - The function "Values", subfunction "Tap several times", of one input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_TAP_FUNCTION_H_
#define IN2_SYSTEMB_TAP_FUNCTION_H_

#include "channel_lock.h"
#include "input_channel.h"
#include "long_keypress.h"
#include "parameters.h"
#include "press_trigger.h"
#include "value_field.h"

#include <sblib/eib/com_objects.h>
#include <sblib/timeout.h>

#include <cstdint>

/**
 * @brief The function "Values", subfunction "Tap several times", of one input, as the ETS has loaded it.
 * @details The keypresses of the input are counted as long as the next one follows within the maximum time between two
 *          operations (the octets at offset 36), which begins again with every counted keypress. When the time has
 *          passed, or when the most keypresses the parameters allow (2 or 3) are counted, the value of that number of
 *          keypresses is sent once: all values on object 0 (setting 27), or each on an object of its own, 0, 1 and 2
 *          (setting 28).
 *
 *          With a type of a value in the octet at offset 23 a keypress that lasts as long as the time at offset 30 is a
 *          long one and sends the value of the octets at offset 16 on object 3; the keypresses that were counted before
 *          are dropped and the release afterwards sends nothing. A keypress then counts when the key is released, else
 *          when the contact makes it pressed. If the maximum time passes while the key is held, the result is decided
 *          when it is released (that keypress counts as well) or by the long keypress.
 *
 *          The lock object (+5, value 1: locked) stops the function: nothing is sent while the channel is locked, a key
 *          that is held counts as released and acts after it is pressed again, the counted keypresses are dropped.
 */
class TapFunction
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

    /// Runs the maximum time and the time of the long keypress, call it in every loop
    void poll();

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    static constexpr uint8_t MAX_TAPS = 3;

    enum class Kind : uint8_t
    {
        None,    //!< not this function or a setting that is not known: the channel stays silent
        Common,  //!< all values go on object 0
        Separate //!< every value goes on an object of its own
    };

    void press();
    void release();
    void count();
    void sendCounted();
    void drop();

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Kind kind = Kind::None;
    uint8_t maxTaps = 0;  //!< the most keypresses that are counted
    bool hasLong = false; //!< a long keypress sends a value
    PressTrigger trigger;
    ValueField taps[MAX_TAPS]; //!< the value of 1, 2 and 3 keypresses
    ValueField longValue;
    uint8_t counted = 0; //!< the keypresses counted so far
    bool decide = false; //!< the maximum time passed while the key is held
    uint32_t maxTimeMs = 0;
    Timeout maxTime;
    LongKeypress key;
    ChannelLock lock;
};

#endif /* IN2_SYSTEMB_TAP_FUNCTION_H_ */
