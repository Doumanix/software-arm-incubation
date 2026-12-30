/*
 *  blind_function.h - The function "Blinds/Shutter" of an input: one input, or two inputs as a pair.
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
 *          With the setting "pressed = move, released = stop" the key moves the blind as soon as it is pressed and
 *          stops it when it is released: two telegrams.
 *
 *          One input alternates its direction (not with "pressed and released"): a move sends the opposite of its
 *          state and remembers it. The state is the status object (+2) and what the input moved last, it starts as up.
 *          A step sends the opposite of the state as well and does not change it, so the steps open the slats after a
 *          move down.
 *
 *          Two inputs form a pair when the first of them is an even channel and the next channel is set to the other
 *          direction of the same setting. Each of them sends its own direction, always the same one for move and
 *          step. They use the objects and the lock of the first channel, the time of each input is its own. Both keys
 *          act on their own, also when they are held at the same time; with "pressed and released" the other key
 *          does nothing while one key moves, not even when it is released. An incomplete pair stays silent.
 *
 *          The lock object (+5, value 1: locked) stops the function: a key that is held then counts as released.
 *          A travel that "pressed and released" started is stopped, any other travel goes on. A key that is held when
 *          the lock ends acts after it is pressed again.
 *
 *          "Group control: Extra long" (setting "short = step, long = move": one input that alternates, or a pair
 *          with the settings 0 and 1) sends the same move on object +3 when the key stays pressed until the time at
 *          offset 36 has passed, counted from the keypress, once per keypress; 0 there means there is none. If that
 *          time is not above the one of the long keypress, the group move follows the move of the long keypress. A
 *          short keypress steps on the objects +1 and +4. Whether the group is active is not in the parameters, the
 *          objects +3 and +4 are not linked then and nothing is sent on them. The other settings do not send there.
 */
class BlindFunction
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
                   BlindFunction& neighbour);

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
        None,       //!< not this function or a setting that is not known: the channel stays silent
        ShortStep,  //!< short keypress: step, long keypress: move
        ShortMove,  //!< short keypress: move, long keypress: step
        PressedMove //!< pressed: move, released: stop
    };

    [[nodiscard]] bool readSetting(uint8_t subType);
    [[nodiscard]] static bool pairComplete(const ApplicationParameters& parameters, uint8_t channel, uint8_t subType);
    void press();
    void release();
    void actWhenLong();
    void actLong();
    void abortKey();
    void setLocked(bool newLocked);
    void move();
    void step();
    void stop();
    void send(uint8_t channelObject, uint8_t value);
    [[nodiscard]] bool otherKeyMoves() const;

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Operation operation = Operation::None;
    bool alternating = false;  //!< one input that alternates its direction
    uint8_t direction = 0;     //!< the direction of an input of a pair: 0 up, 1 down
    bool longDone = false;     //!< the long keypress acted, the release does nothing
    bool groupEnabled = false; //!< a time for the extra long keypress is set (short = step, long = move)
    bool extraDue = false;     //!< the time of the extra long keypress is over, the move of the long keypress is not
    uint8_t lastMove = 0;      //!< the direction of the last move of this input, the group moves the same way
    bool moving = false;       //!< "pressed and released": the key moves the blind, the stop is not sent
    LongKeypress key;
    LongKeypress extraKey; //!< the time for the extra long keypress
    ToggleState toggleState;
    ChannelLock lock;
    BlindFunction* neighbour = nullptr;  //!< the other input of the pair, nullptr for one input
    BlindFunction* lockHolder = nullptr; //!< the function whose lock object counts: this, or the first of a pair
};

#endif /* IN2_SYSTEMB_BLIND_FUNCTION_H_ */
