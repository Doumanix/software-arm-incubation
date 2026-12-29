/*
 *  press_trigger.h - The contact change that presses the key of an input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_PRESS_TRIGGER_H_
#define IN2_SYSTEMB_PRESS_TRIGGER_H_

#include "input_channel.h"
#include "parameters.h"

#include <cstdint>

/**
 * @brief The parameter "Send value when": the contact is pressed after the closing or after the opening.
 * @details The octet holds 1 (closing) or 0 (opening). Any other value, among them "closing and opening", is not
 *          known: the trigger is not valid and the function that reads it stays silent.
 */
class PressTrigger
{
public:
    /**
     * @brief Reads the octet of @p channel.
     * @param parameters  the loaded parameters
     * @param channel     the channel, from 0
     * @return true if the octet holds a contact change this class knows
     */
    [[nodiscard]] bool configure(const ApplicationParameters& parameters, uint8_t channel);

    /// true if @p input is the contact change after which the key is pressed
    [[nodiscard]] bool pressing(Edge input) const;

    /// true if @p input is the contact change after which the key is released
    [[nodiscard]] bool releasing(Edge input) const;

private:
    Edge pressEdge = Edge::None;
    Edge releaseEdge = Edge::None;
};

#endif /* IN2_SYSTEMB_PRESS_TRIGGER_H_ */
