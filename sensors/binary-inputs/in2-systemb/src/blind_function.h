/*
 *  blind_function.h - The function "Blinds/Shutter" of an input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_BLIND_FUNCTION_H_
#define IN2_SYSTEMB_BLIND_FUNCTION_H_

#include "channel_lock.h"
#include "input_channel.h"
#include "long_keypress.h"
#include "parameters.h"
#include "toggle_state.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief The function "Blinds/Shutter" of one input, as the ETS has loaded it.
 * @details The function evaluates the octets of the parameter segment, not the selection of the ETS. A channel that is
 *          set to another function, or to a setting this class does not know, stays silent.
 *
 *          The objects use the direction 0 for up and 1 for down. The object "move" (+0) starts the travel, the object
 *          "step" (+1) stops it or moves the slats by one step. A short keypress, released before the time for the
 *          long keypress has passed, acts when the key is released. A long keypress acts when the time has passed.
 *          One of them moves, the other one steps, as the setting says. A keypress sends at most one telegram.
 *
 *          One input alternates its direction: a move sends the opposite of its state and remembers it. The state is
 *          the status object (+2) and what the input moved last, it starts as up. A step sends the opposite of the
 *          state as well and does not change it, so the steps open the slats after a move down.
 *
 *          The lock object (+5, value 1: locked) stops the function: a key that is held then counts as released.
 *          A travel that runs goes on. A key that is held when the lock ends acts after it is pressed again.
 *
 *          Not supported: "Group control: Extra long". The objects +3 and +4 send nothing.
 */
class BlindFunction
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
     * @param readStatus  request the status object from the bus
     */
    void start(bool readStatus);

    /// The debounced input changed
    void edge(Edge input);

    /// Runs the time of the long keypress, call it in every loop
    void poll();

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    /// What a keypress does
    enum class Operation : uint8_t
    {
        None,      //!< not this function or a setting that is not known: the channel stays silent
        ShortStep, //!< short keypress: step, long keypress: move
        ShortMove  //!< short keypress: move, long keypress: step
    };

    void press();
    void release();
    void actWhenLong();
    void move();
    void step();
    void send(uint8_t channelObject, uint8_t value);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Operation operation = Operation::None;
    bool longDone = false; //!< the long keypress acted, the release does nothing
    LongKeypress key;
    ToggleState toggleState;
    ChannelLock lock;
};

#endif /* IN2_SYSTEMB_BLIND_FUNCTION_H_ */
