/*
 *  fixture.cpp - Resets the emulated power-on state before each test case
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16.h"
#include "app_in.h"

extern void resetIn16Application();

In16TestFixture::In16TestFixture()
{
    // HostTestFixture has reset the emulated hardware and the system time.
    resetIn16Application();

    resetGlobalBcu(&bcu);
    // ScenarioDevice::start() loads the EEPROM image of the case and runs setup().
}
