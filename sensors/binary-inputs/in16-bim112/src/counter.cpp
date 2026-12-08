/*
 *  counter.cpp -
 *
 *  Copyright (c) 2015 Deti Fliegl <deti@fliegl.de>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter.h"
#include "app_in.h"

// the following actions for individually configured channels
#define COUNT_ON_RISING_EDGE         0x0000
#define COUNT_ON_FALLING_EDGE        0x0001
#define COUNT_ON_ANY_EDGE            0x0002

// Value of the reset object while no telegram has written it. The object is neither read nor sent (read and transmit
// flag disabled in the product database); a group write stores 0 or 1, so a write of either value resets the counter.
constexpr uint8_t ResetObjectIdle = 0xff;

Counter::Counter(unsigned int no, unsigned int longPress,
        unsigned int channelConfig, unsigned int busReturn, unsigned int value) :
        _Switch_(no, longPress)
{
    modeCounter = bcu.userEeprom->getUInt8(channelConfig + 0x03);
    txDiffCounter = bcu.userEeprom->getUInt16(channelConfig + 0x1c);

    debug_eeprom("Channel EEPROM:", channelConfig, 46);

    resetComObjNo = 5 * no;
    counterComObjNo = 5 * no + 3;
    bcu.comObjects->objectSetValue(resetComObjNo, ResetObjectIdle);
}

void Counter::inputChanged(int value)
{
    int counter = bcu.comObjects->objectRead(counterComObjNo);
    int countok = 0;
    if (modeCounter == COUNT_ON_RISING_EDGE && value)
    {
        counter++;
        countok = 1;
    }
    if (modeCounter == COUNT_ON_FALLING_EDGE && !value)
    {
        counter++;
        countok = 1;
    }
    if (modeCounter == COUNT_ON_ANY_EDGE)
    {
        counter++;
        countok = 1;
    }
    if (countok)
    {
        if ((txDiffCounter != 0) && !(counter % txDiffCounter))
        {
            bcu.comObjects->objectWrite(counterComObjNo, counter);
        }
        else
        {
            bcu.comObjects->objectSetValue(counterComObjNo, counter);
        }
    }
}

void Counter::checkPeriodic(void)
{
    if (bcu.comObjects->objectRead(resetComObjNo) != ResetObjectIdle)
    {
        bcu.comObjects->objectSetValue(resetComObjNo, ResetObjectIdle);
        bcu.comObjects->objectSetValue(counterComObjNo, 0);
    }
}
