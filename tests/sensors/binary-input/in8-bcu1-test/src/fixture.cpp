/*
 *  fixture.cpp - Resets the emulated power-on state before each test case
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in8.h"
#include "app_in8.h"

extern void resetIn8Application();

In8TestFixture::In8TestFixture()
{
    // HostTestFixture has reset the emulated hardware and the system time.
    _refState = {};
    _stepState = {};
    resetIn8Application();

    resetGlobalBcu(&bcu);
    // executeTestOnBcu resets flash, initializes transport/bus and runs setup()
    // with each case's EEPROM. Keep all telegram assertions there.
}
