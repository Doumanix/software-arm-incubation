/*
 *  dim_steps_function.h - The function "Dimming", subfunction "dimming with steps", of one input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_DIM_STEPS_FUNCTION_H_
#define IN2_SYSTEMB_DIM_STEPS_FUNCTION_H_

#include "channel_lock.h"
#include "input_channel.h"
#include "long_keypress.h"
#include "parameters.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief The function "Dimming", subfunction "dimming with steps", of one input, as the ETS has loaded it.
 * @details The input sends a dim value of 1 octet on object 4, between a lower limit (offset 12) and an upper limit
 *          (offset 16). A channel with the function 5 and the setting 1 is this function, unless it is the first input
 *          of a pair of the function "Shift value" (ValueShiftFunction). The contact that closes presses the key, the
 *          contact that opens releases it; the setting of the offset 38 is not offered by the ETS and not read, as in
 *          DimFunction.
 *
 *          A short keypress, released before the time for the long keypress (offset 30) has passed, toggles when the
 *          key is released: above the lower limit it sends the lower limit, otherwise the upper limit. A long keypress
 *          sends a step (offset 4) when the time has passed and another one after the same time again, as long as the
 *          key is held (assumption: the ETS offers no time for the repetition). Every step sends the new value. At a
 *          limit the limit is sent once and the repetition ends. Releasing a key after a long keypress sends nothing.
 *
 *          The direction of a long keypress is brighter at the lower limit and darker at the upper limit. Between
 *          the limits it is the opposite of the last long keypress, darker the first time after the start
 *          (assumption). A short keypress does not change it.
 *
 *          The dim value starts as the lower limit. The status object (object 3) sets it, also to a value outside of
 *          the limits; the next step moves it back between them. While the key is held the status does not change the
 *          value (assumption), so that values of the actuator on the way do not shift the steps.
 *
 *          The lock object (+5, value 1: locked) stops the function: nothing is sent while the channel is locked, a key
 *          that is held counts as released and acts after it is pressed again. The status object is followed while
 *          locked.
 *
 *          The channel stays silent with the step 0, with a lower limit that is not below the upper limit and with an
 *          object type other than 1 octet in the parameters. A dim value does not go on an object of another type.
 */
class DimStepsFunction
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

    /// Runs the time of the long keypress and the repetition, call it in every loop
    void poll();

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    [[nodiscard]] static bool isDimmingSteps(const ApplicationParameters& parameters, uint8_t channel);
    [[nodiscard]] bool configureLimits(const ApplicationParameters& parameters, uint8_t channel);
    void press();
    void release();
    void stepWhenLong();
    [[nodiscard]] bool brighter() const;
    void send(uint8_t newLevel);
    void setLocked(bool newLocked);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    bool active = false; //!< the channel is this function and not silent
    uint8_t step = 0;
    uint8_t lowerLimit = 0;
    uint8_t upperLimit = 0;
    uint8_t level = 0;        //!< the dim value
    bool pressed = false;     //!< the key is held and acts
    bool longPress = false;   //!< the key that is held has sent its first step
    bool lastBrighter = true; //!< the last long keypress dimmed brighter; the first one counts as brighter
    LongKeypress key;         //!< the time of the long keypress and of the repetition
    ChannelLock lock;
};

#endif /* IN2_SYSTEMB_DIM_STEPS_FUNCTION_H_ */
