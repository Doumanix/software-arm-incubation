/*
 *  dim_function.h - The function "Dimming" of an input: one input, or two inputs as a pair.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_DIM_FUNCTION_H_
#define IN2_SYSTEMB_DIM_FUNCTION_H_

#include "channel_lock.h"
#include "input_channel.h"
#include "parameters.h"
#include "toggle_state.h"

#include <sblib/eib/com_objects.h>
#include <sblib/timeout.h>

#include <cstdint>

/**
 * @brief The function "Dimming" of one input, as the ETS has loaded it.
 * @details The function evaluates the octets of the parameter segment, not the selection of the ETS. A channel that is
 *          set to another function, or to a setting this class does not know, stays silent. That includes "dimming
 *          with steps".
 *
 *          A short keypress, released before the time for the long keypress has passed, switches when the key is
 *          released. A long keypress sends one dim command when the time has passed and the stop command when the key
 *          is released. The time of the parameters counts from the debounced closing of the contact.
 *
 *          One input toggles on a short keypress: it sends the opposite of its state. The state is the status object
 *          and what the input sent itself, it starts as off. The input dims brighter when the state is off. Otherwise
 *          it dims in the direction opposite to the last time, darker the first time after the start. With the
 *          setting "threshold value" the direction follows the status of the dim value instead: below the threshold it
 *          dims brighter, otherwise darker. Until the bus sends the status, it counts as 0.
 *
 *          Two inputs form a pair when the first of them is an even channel and the next channel is set to the
 *          opposite direction. The input that is set to brighter switches ON and dims brighter, the other one switches
 *          OFF and dims darker. They use the objects, the dim commands and the lock of the first channel, the time of
 *          each input is its own. An incomplete pair stays silent. While one key of the pair dims, the other one does
 *          nothing, not even when it is released.
 *
 *          Objects of the channel (numbers relative to its first object): 0 switch, 1 dim command, 2 status for
 *          toggling and 3 status of the dim value (one input only; the latter only with the threshold), 5 lock object.
 *
 *          The lock object (value 1: locked) stops the function: a key that is held then counts as released, a dim
 *          command that runs is stopped. A key that is held when the lock ends acts after it is pressed again.
 */
class DimFunction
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
                   DimFunction& neighbour);

    /**
     * @brief The start-up delay is over.
     * @param readStatus  request the status objects from the bus
     */
    void start(bool readStatus);

    /// The debounced input changed
    void edge(Edge input);

    /// Runs the time of the long keypress and ends the dimming of a key that was released, call it in every loop
    void poll();

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    enum class Kind : uint8_t
    {
        None,            //!< not this function or a setting that is not known: the channel stays silent
        Single,          //!< one input, the direction follows the state
        SingleThreshold, //!< one input, the direction follows the status of the dim value
        PairBrighter,    //!< input of a pair that switches ON and dims brighter
        PairDarker       //!< input of a pair that switches OFF and dims darker
    };

    [[nodiscard]] static Kind pairKind(const ApplicationParameters& parameters, uint8_t channel, uint8_t subType);
    void press();
    void release();
    void beginDimmingWhenLong();
    void endDimming();
    void abortKey();
    void setLocked(bool newLocked);
    void send(uint8_t channelObject, uint8_t value);
    [[nodiscard]] bool switchValue();
    [[nodiscard]] bool brighter() const;
    [[nodiscard]] bool isPair() const;
    [[nodiscard]] bool neighbourDimming() const;

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Kind kind = Kind::None;
    uint8_t darkerCommand = 0;
    uint8_t brighterCommand = 0;
    uint8_t threshold = 0;
    uint8_t dimValue = 0;     //!< the status of the dim value
    bool lastBrighter = true; //!< the last dim command was brighter; the first one counts as brighter
    bool pressed = false;     //!< the key is held and counts
    bool active = false;      //!< the dim command was sent, the stop command is not
    uint32_t longKeypressMs = 0;
    Timeout longKeypress;
    ToggleState toggleState;
    ChannelLock lock;
    DimFunction* neighbour = nullptr;  //!< the other input of the pair, nullptr for one input
    DimFunction* lockHolder = nullptr; //!< the function whose lock object counts: this, or the first of a pair
};

#endif /* IN2_SYSTEMB_DIM_FUNCTION_H_ */
