/*
 *  group_control.h - The group control of an input: what a key that is held sends after the time of the long and
 *                    of the extra long keypress.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_GROUP_CONTROL_H_
#define IN2_SYSTEMB_GROUP_CONTROL_H_

#include "key_action.h"
#include "key_stages.h"
#include "parameters.h"
#include "value_field.h"

#include <sblib/eib/com_objects.h>
#include <cstdint>

/**
 * @brief The "innovative group control" of an input of "Switch" or "Send values".
 * @details The value of the input goes on its main object at once, when the key is pressed. If the key stays pressed,
 *          the group "long" follows when the time at offset 30 has passed (object 2) and the group "extra long" when
 *          the time at offset 36 has passed (object 4). Both times count from the pressing of the key. Each stage
 *          sends once per keypress, the release sends nothing. A time of 0 for the extra long keypress means that
 *          there is none. If that time is not above the one of the long keypress, each stage comes at its own time,
 *          and in one pass of the main loop the long keypress comes first.
 *
 *          The stages send what their codes name (KeyAction): "group" codes send the value that the input has sent
 *          on its main object, other codes of the function a fixed value. The owner of the input sets the values of
 *          the inputs before the key is pressed, and decides which key presses and which one releases.
 */
class GroupControl
{
public:
    /// Which octets hold the actions of an input and which codes the function knows
    struct Setup
    {
        uint32_t longCodeOffset;  //!< the octet with the code of the long keypress
        uint32_t extraCodeOffset; //!< the octet with the code of the extra long keypress
        KeyAction::Allowed allowed;
        bool extraNeedsLong; //!< the extra long keypress only comes with a long keypress that sends
    };

    /**
     * @brief Reads the times and the codes of @p channel; the group is off if no stage sends.
     * @param comObjects   the group objects of the device
     * @param parameters   the loaded parameters
     * @param channel      the channel, from 0
     * @param firstObject  the first object of the channel
     * @param setup        the octets and the codes of the input
     */
    void configure(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t channel, int firstObject,
                   const Setup& setup);

    /// Forgets the codes and the values: the group control is off
    void reset();

    /// Sets the value that the group codes of the input @p input (0 first, 1 second) send; empty: they send nothing
    void setValue(uint8_t input, const ValueField& value);

    /// The key is pressed: the times begin
    void press();

    /// The key is released: a stage whose time is over comes first, the open stages are dropped
    void release();

    /// The key does not count any more, the open stages are dropped
    void abort();

    /// Sends the stages whose time has passed, call it in every loop
    void poll();

private:
    ComObjects* comObjects = nullptr;
    bool enabled = false;
    KeyStages stages;
    KeyAction longAction;
    KeyAction extraAction;
    ValueField values[KeyAction::GROUP_INPUTS];
};

#endif /* IN2_SYSTEMB_GROUP_CONTROL_H_ */
