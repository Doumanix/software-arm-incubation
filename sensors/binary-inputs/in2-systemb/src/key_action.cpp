/*
 *  key_action.cpp - What a keypress sends on one object: the code of an octet of the parameters.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#include "key_action.h"

namespace
{
    /// The codes of a keypress that name the type of a value: the types of "Send values" without the 1 bit type
    constexpr uint8_t FIRST_VALUE_CODE = ValueField::TYPE_BIT_2;
} // namespace

void KeyAction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                          const uint8_t channel, const uint8_t code, const uint32_t valueOffset, const Allowed allowed,
                          const int sendObject, const int status)
{
    comObjects = &comObjectsInstance;
    object = sendObject;
    statusObject = status;
    kind = Kind::None;
    groupInput = 0;
    value.clear();
    ownState.configure(comObjectsInstance, statusObject);
    state = &ownState;
    statusFollowed = false;

    if ((allowed == Allowed::Group) && ((code == CODE_GROUP_FIRST) || (code == CODE_GROUP_SECOND)))
    {
        kind = Kind::Group;
        groupInput = code - CODE_GROUP_FIRST;
        return;
    }

    const bool bit = (code == CODE_OFF) || (code == CODE_ON);
    if (bit && (allowed != Allowed::Group))
    {
        kind = Kind::Value;
        value.configureConstant(ValueField::TYPE_BIT_1, code);
        return;
    }

    if (allowed != Allowed::Keypress)
    {
        return;
    }
    if (code == CODE_TOGGLE)
    {
        kind = Kind::Toggle;
    }
    else if (isKeypressCode(code))
    {
        kind = Kind::Value;
        value.configureType(code, parameters, channel, valueOffset);
    }
}

bool KeyAction::isKeypressCode(const uint8_t code)
{
    if ((code == CODE_OFF) || (code == CODE_ON) || (code == CODE_TOGGLE))
    {
        return true;
    }
    return (code >= FIRST_VALUE_CODE) && ValueField::isValueType(code);
}

void KeyAction::shareStateOf(KeyAction& other)
{
    state = other.state;
    if (kind == Kind::Toggle)
    {
        other.statusFollowed = true; // the status object belongs to the other action, which must follow it
    }
}

void KeyAction::requestStatus()
{
    if ((kind == Kind::Toggle) || statusFollowed)
    {
        state->requestStatus();
    }
}

void KeyAction::updateState()
{
    if ((kind == Kind::Toggle) || statusFollowed)
    {
        state->update();
    }
}

void KeyAction::send(const ValueField* groupValues)
{
    if (kind == Kind::Value)
    {
        value.send(*comObjects, object);
    }
    else if ((kind == Kind::Group) && (groupValues != nullptr))
    {
        groupValues[groupInput].send(*comObjects, object);
    }
    else if (kind == Kind::Toggle)
    {
        ValueField toggled;
        toggled.configureConstant(ValueField::TYPE_BIT_1, state->toggle());
        toggled.send(*comObjects, object);
    }
}
