/*
 *  value_shift_function.h - The function "Values", subfunction "Shift value", of two inputs as a pair.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_VALUE_SHIFT_FUNCTION_H_
#define IN2_SYSTEMB_VALUE_SHIFT_FUNCTION_H_

#include "channel_lock.h"
#include "input_channel.h"
#include "long_keypress.h"
#include "parameters.h"
#include "press_trigger.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief The function "Values", subfunction "Shift value", of two inputs as a pair, as the ETS has loaded it.
 * @details A value of 1 octet moves by a step, between a lower and an upper limit. The first input of a pair (the
 *          even channel with the setting 1) moves it up, the second input (the next channel with the setting 0) moves
 *          it down. Both use the parameters, the objects and the lock of the first channel and one value. A keypress
 *          moves the value at once and sends it on object 0; it stops at the limits and never leaves the 1 octet. At a
 *          limit the limit is sent again. The step 0 and a lower limit above the upper one make the pair silent. The
 *          setting 1 of an input that is not the first input of such a pair is "dimming in steps" (DimStepsFunction).
 *
 *          The value starts as the lower limit. The status object (object 3) sets it, also to a value outside of the
 *          limits; the next step moves it back between them.
 *
 *          If the bits for the timers (offset 32) are both set, the key sends a step again every time of the octets at
 *          offset 30 while it is held, until the limit is sent.
 *
 *          The lock object (+5, value 1: locked) stops the function: nothing is sent while the channel is locked, a key
 *          that is held counts as released and acts after it is pressed again. The status object is followed while
 *          locked.
 */
class ValueShiftFunction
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
                   ValueShiftFunction& neighbour);

    /// The application starts: requests the status object if @p readStatus
    void start(bool readStatus);

    /// The debounced input changed
    void edge(Edge input);

    /// Runs the repetition, call it in every loop
    void poll();

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    enum class Kind : uint8_t
    {
        None, //!< not this function or a setting that is not known: the channel stays silent
        Up,   //!< the first input
        Down  //!< the second input
    };

    [[nodiscard]] static Kind kindOf(const ApplicationParameters& parameters, uint8_t channel);
    [[nodiscard]] bool configureLimits(const ApplicationParameters& parameters, uint8_t channel);
    void press();
    void shift();
    void setLocked(bool newLocked);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Kind kind = Kind::None;
    uint8_t step = 0;
    uint8_t lowerLimit = 0;
    uint8_t upperLimit = 0;
    uint8_t level = 0;    //!< the value, of the first input of a pair
    bool repeats = false; //!< a key that is held sends a step again
    PressTrigger trigger;
    LongKeypress key;                     //!< the time of the repetition
    ChannelLock lock;                     //!< the lock of the first input of a pair
    ValueShiftFunction* holder = nullptr; //!< keeps the value and the lock: this, or the first channel of a pair
};

#endif /* IN2_SYSTEMB_VALUE_SHIFT_FUNCTION_H_ */
