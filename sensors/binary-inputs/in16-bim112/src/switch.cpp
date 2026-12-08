/*
 *  switch.cpp - 
 *
 *  Copyright (c) 2015 Martin Glueck <martin@mangari.org>
 *  Copyright (c) 2015 Deti Fliegl <deti@fliegl.de>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "switch.h"
#include "app_in.h"

/**
 * Channel actions
 */
// the following actions for individually configured channels
#define SEND_ON_RISING_EDGE         0x0000
#define TOGGLE_RISING_EDGE          0x0001
#define SEND_ON_FALLING_EDGE        0x0002
#define TOGGLE_FALLING_EDGE         0x0003
#define SEND_STATE                  0x0005
#define SEND_STATE_ON_DELAY         0x0008
#define SEND_STATE_OFF_DELAY        0x0009
#define SEND_VALUE_RISING_EDGE      0x0100
#define SEND_VALUE_FALLING_EDGE     0x0102
#define SEND_VALUE_ANY_EDGE         0x0104

// the following actions are if two channels are grouped
#define GROUP_SEND_ON               0x000C
#define GROUP_SEND_OFF              0x000D

// the following actions are for the short/long operation
#define LS_SEND_OFF                 0x00
#define LS_SEND_ON                  0x01
#define LS_TOGGLE                   0x02
#define LS_SEND_VALUE               0x03
#define LS_DO_NOTHING               0xFF

void _Switch_::setLock(unsigned int value)
{
    Channel::setLock(value);
    timeout.stop();
}

void Switch::setLock(unsigned int value)
{
    if (action == SEND_STATE)
    {   // the cycle keeps its timing during the lock, checkPeriodic() sends nothing while locked
        Channel::setLock(value);
    }
    else
    {   // a running delay ends
        _Switch_::setLock(value);
    }
}

void Switch::lockedInputChanged(int value)
{
    // the cycle after the lock sends the current state, the edge itself is not sent
    inputState = value;
}

Switch::Switch(unsigned int no, unsigned int longPress,
        unsigned int channelConfig, unsigned int busReturn, unsigned int value) :
        _Switch_(no, longPress)
{
    action = bcu.userEeprom->getUInt16(channelConfig + 2);
    usage_falling = bcu.userEeprom->getUInt8(channelConfig + 4);
    usage_rising = bcu.userEeprom->getUInt8(channelConfig + 8);
    delay = bcu.userEeprom->getUInt16(channelConfig + 0x1E) * 1000;
    repeat = bcu.userEeprom->getUInt8(channelConfig + 0x20) & 0x03;
    inputState = value;

    if ((action & GROUP_SEND_ON) == GROUP_SEND_ON)
    {
        valueComObjNo = (number & 0xfffe) * 5;
        statusComObjNo = (number & 0xfffe) * 5 + 1;
        grouped = true;
    }
    else
    {
        valueComObjNo = number * 5;
        statusComObjNo = number * 5 + 1;
    }

    debug_eeprom("Channel EEPROM:", channelConfig, 46);

    if (busReturn)
    {
        switch (action)
        {
        case TOGGLE_RISING_EDGE:
        case TOGGLE_FALLING_EDGE:
            bcu.comObjects->requestObjectRead(statusComObjNo);
            break;
        case SEND_STATE:
        case SEND_VALUE_ANY_EDGE:
            // only the own parameter of the bus return action (K+0x20 bits 0x08, 0x04) sends, neither the bits
            // of the cycle nor the query of the values for toggling
            if (!(bcu.userEeprom->getUInt8(channelConfig + 0x20) & 0x0C))
            {
                break;
            }
            if (value)
                bcu.comObjects->objectWrite(valueComObjNo, usage_rising);
            else
                bcu.comObjects->objectWrite(valueComObjNo, usage_falling);
            break;
        default:
            break;
        }
    }
    if (repeat)
    {   // the cycle runs from the end of the start-up time, an edge does not restart it
        timeout.start(delay);
    }

}

void Switch::inputChanged(int value)
{
    int objValue = -1;

    inputState = value;
    if (value)
    {   // this change is a rising edge
        switch (action)
        {
        case SEND_ON_RISING_EDGE:
            objValue = usage_rising;
            break;
        case TOGGLE_RISING_EDGE:
            objValue = !bcu.comObjects->objectRead(statusComObjNo);
            break;
        case GROUP_SEND_ON:
            objValue = 1;
            break;
        case GROUP_SEND_OFF:
            objValue = 0;
            break;
        case SEND_STATE:
            objValue = usage_rising;
            break;
        case SEND_STATE_ON_DELAY:
            timeout.start(delay);
            break;
        case SEND_STATE_OFF_DELAY:
            if (timeout.started())
            {   // the edge ends the running switch-off delay, nothing is sent
                timeout.stop();
            }
            else
            {
                objValue = 1;
            }
            break;
        case SEND_VALUE_RISING_EDGE:
        case SEND_VALUE_ANY_EDGE:
            objValue = usage_rising;
            break;
        }
    }
    else
    {   // this change is a falling edge
        switch (action)
        {
        case SEND_ON_FALLING_EDGE:
            objValue = usage_falling;
            break;
        case TOGGLE_FALLING_EDGE:
            objValue = !bcu.comObjects->objectRead(statusComObjNo);
            break;
        case SEND_STATE:
            objValue = usage_falling;
            break;
        case SEND_STATE_ON_DELAY:
            if (timeout.started())
            {   // the edge ends the running switch-on delay, nothing is sent
                timeout.stop();
            }
            else
            {
                objValue = 0;
            }
            break;
        case SEND_STATE_OFF_DELAY:
            timeout.start(delay);
            break;
        case SEND_VALUE_ANY_EDGE:
        case SEND_VALUE_FALLING_EDGE:
            objValue = usage_falling;
            break;
        }
    }
    if (objValue != -1 && (repeat || !timeout.started()))
    {
        bcu.comObjects->objectWrite(valueComObjNo, objValue);
    }
}

void Switch::checkPeriodic(void)
{
    if (timeout.started() && timeout.expired())
    {
        int objValue = -1;
        switch (action)
        {
        case SEND_STATE_ON_DELAY:
            objValue = 1;
            break;
        case SEND_STATE_OFF_DELAY:
            objValue = 0;
            break;
        case SEND_STATE:
            // the cycle sends the value of the input state, not the value of the object
            if (inputState)
            {
                objValue = usage_rising;
            }
            else
            {
                objValue = usage_falling;
            }
            timeout.start(delay);
            break;
        }
        if (objValue != -1 && !locked)
        {
            bcu.comObjects->objectWrite(valueComObjNo, objValue);
        }
        if (repeat)
        {
            timeout.start(delay);
        }
    }
}

Switch2Level::Switch2Level(unsigned int no, unsigned int longPress,
        unsigned int channelConfig, unsigned int busReturn, unsigned int value) :
        _Switch_(no, longPress)
{
    shortAction = bcu.userEeprom->getUInt8(channelConfig + 0x14);
    longAction = bcu.userEeprom->getUInt8(channelConfig + 0x17);
    usage_falling = bcu.userEeprom->getUInt8(channelConfig + 0x04);
    usage_rising = bcu.userEeprom->getUInt8(channelConfig + 0x10);

    valueComObjNo = number * 5;
    statusComObjNo = number * 5 + 1;
    valueLongComObjNo = number * 5 + 2;
    statusLongComObjNo = number * 5 + 3;

    if (busReturn)
    {
        switch (shortAction)
        {
        case LS_TOGGLE:
            bcu.comObjects->requestObjectRead(statusComObjNo);
            break;
        default:
            break;
        }
        switch (longAction)
        {
        case LS_TOGGLE:
            bcu.comObjects->requestObjectRead(statusLongComObjNo);
            break;
        default:
            break;
        }
    }
}

void Switch2Level::inputChanged(int value)
{
    int objValue = -1;

    if (value)
    {   // this change is a rising edge, just start the long pressed timeout
        // if a falling edge occurs before the timeout expires
        // the short action will be triggered
        // if the long press timeout expires -> the long press action will be
        // triggered
        timeout.start(longPressTime);
    }
    else
    {   // this change is a falling edge
        // only handle the falling edge if we don't had a long pressed
        // for the last rising edge
        if (timeout.started())
        {
            switch (shortAction)
            {
            case LS_SEND_OFF:
                objValue = 0;
                break;
            case LS_SEND_ON:
                objValue = 1;
                break;
            case LS_TOGGLE:
                objValue = !bcu.comObjects->objectRead(statusComObjNo);
                break;
            case LS_SEND_VALUE:
                objValue = usage_falling & 0xFF;
                break;
            case LS_DO_NOTHING:
                break;
            }
            timeout.stop();
            if (objValue != -1)
            {
                bcu.comObjects->objectWrite(valueComObjNo, objValue);
            }
        }
    }
}

void Switch2Level::checkPeriodic(void)
{
    int objValue = -1;
    if (timeout.started() && timeout.expired())
    {
        switch (longAction)
        {
        case LS_SEND_OFF:
            objValue = 0;
            break;
        case LS_SEND_ON:
            objValue = 1;
            break;
        case LS_TOGGLE:
            objValue = !bcu.comObjects->objectRead(statusLongComObjNo);
            break;
        case LS_SEND_VALUE:
            objValue = usage_rising & 0xFF;
            break;
        case LS_DO_NOTHING:
            break;
        }
        if (objValue != -1)
        {
            bcu.comObjects->objectWrite(valueLongComObjNo, objValue);
        }
    }
}
