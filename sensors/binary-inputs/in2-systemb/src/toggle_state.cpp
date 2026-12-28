/*
 *  toggle_state.cpp - The state a toggling input knows about its actuator.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "toggle_state.h"

void ToggleState::configure(ComObjects& comObjectsInstance, const int statusObject)
{
    comObjects = &comObjectsInstance;
    object = statusObject;
    isOn = false;
}

bool ToggleState::toggle()
{
    isOn = !isOn;
    return isOn;
}

void ToggleState::update()
{
    isOn = (comObjects->objectRead(object) != 0);
}

void ToggleState::requestStatus()
{
    comObjects->requestObjectRead(object);
}
