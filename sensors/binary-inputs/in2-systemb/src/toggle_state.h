/*
 *  toggle_state.h - The state a toggling input knows about its actuator.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_TOGGLE_STATE_H_
#define IN2_SYSTEMB_TOGGLE_STATE_H_

#include <sblib/eib/com_objects.h>

/**
 * @brief The on/off state of the actuator of a toggling input.
 * @details The state starts as off. The bus sets it through the status object, and a toggle sets it as well.
 */
class ToggleState
{
public:
    /**
     * @brief Selects the status object and sets the state to off.
     * @param comObjects    the group objects of the device
     * @param statusObject  the number of the status object
     */
    void configure(ComObjects& comObjects, int statusObject);

    /// Sets the state to the opposite and returns it
    [[nodiscard]] bool toggle();

    /// Takes the value of the status object after the bus wrote it
    void update();

    /// Asks the bus for the status object
    void requestStatus();

    /// true if the actuator is on
    [[nodiscard]] bool on() const { return isOn; }

private:
    ComObjects* comObjects = nullptr;
    int object = 0;
    bool isOn = false;
};

#endif /* IN2_SYSTEMB_TOGGLE_STATE_H_ */
