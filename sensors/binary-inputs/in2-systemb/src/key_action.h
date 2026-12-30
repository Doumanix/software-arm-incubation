/*
 *  key_action.h - What a keypress sends on one object: the code of an octet of the parameters.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_KEY_ACTION_H_
#define IN2_SYSTEMB_KEY_ACTION_H_

#include "parameters.h"
#include "toggle_state.h"
#include "value_field.h"

#include <sblib/eib/com_objects.h>
#include <cstdint>

/**
 * @brief The action of a keypress or of a stage of it, named by one octet of the parameters.
 * @details The octets at the offsets 20 to 23, 34 and 35 of a channel name the action by the same codes:
 *          0 and 1 send OFF and ON (1 bit), 2 toggles (1 bit, with a status object), 4 and 5 send the value the
 *          first or the second input has sent on its object (group), 14 to 20 send the value of the type that the code
 *          names, 255 sends nothing. A value only goes on an object of the matching object type; any other
 *          object is left alone. Each function accepts the codes it knows (Allowed), any other code sends nothing.
 */
class KeyAction
{
public:
    static constexpr uint8_t CODE_OFF = 0;
    static constexpr uint8_t CODE_ON = 1;
    static constexpr uint8_t CODE_TOGGLE = 2;
    static constexpr uint8_t CODE_GROUP_FIRST = 4;  //!< the value the first input has sent
    static constexpr uint8_t CODE_GROUP_SECOND = 5; //!< the value the second input has sent
    static constexpr uint8_t CODE_NONE = 255;

    /// Number of the inputs whose value a group code can name
    static constexpr uint8_t GROUP_INPUTS = 2;

    /// The codes a function knows
    enum class Allowed : uint8_t
    {
        Bits,    //!< 0 and 1
        Group,   //!< 4 and 5
        Keypress //!< 0, 1, 2 and the types of a value from 15 on
    };

    /**
     * @brief Reads the code and, for the code of a value, its field.
     * @param comObjects    the group objects of the device
     * @param parameters    the loaded parameters
     * @param channel       the channel, from 0
     * @param code          the octet that names the action
     * @param valueOffset   the first octet of the field of the value, if the code is the type of a value
     * @param allowed       the codes the function knows
     * @param object        the object that sends
     * @param statusObject  the status object of toggling
     */
    void configure(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t channel, uint8_t code,
                   uint32_t valueOffset, Allowed allowed, int object, int statusObject);

    /// true if @p code is one of the codes of a short or long keypress that sends something
    [[nodiscard]] static bool isKeypressCode(uint8_t code);

    /// The toggling uses the state of @p other, which must outlive this action; the state of the inputs of a pair.
    /// If this action toggles, @p other asks for and takes the status object even if it does not toggle itself.
    void shareStateOf(KeyAction& other);

    /// Asks the bus for the status object, if the action toggles
    void requestStatus();

    /// The bus updated the status object: takes its value, if the action toggles
    void updateState();

    /// true if the action sends something, which may still be nothing if the value of a group code is empty
    [[nodiscard]] bool sends() const { return kind != Kind::None; }

    /// true if the action toggles
    [[nodiscard]] bool toggles() const { return kind == Kind::Toggle; }

    /// Sends the action; @p groupValues are the values of the inputs for the group codes, nullptr if there are none
    void send(const ValueField* groupValues);

private:
    enum class Kind : uint8_t
    {
        None,   //!< sends nothing
        Value,  //!< sends the value of the field
        Toggle, //!< sends the opposite of the state
        Group   //!< sends the value of an input
    };

    ComObjects* comObjects = nullptr;
    int object = 0;
    int statusObject = 0;
    Kind kind = Kind::None;
    bool statusFollowed = false; //!< another action toggles the state of this one: its status object counts
    uint8_t groupInput = 0; //!< the input whose value a group code sends, from 0
    ValueField value;
    ToggleState ownState;
    ToggleState* state = &ownState;
};

#endif /* IN2_SYSTEMB_KEY_ACTION_H_ */
