/*
 *  fixture.cpp - Resets the emulated power-on state before each test case
 *
 *  Copyright (c) 2026 Doumanix <doumanix@gmx.de>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8.h"
#include "app_out8.h"

extern void resetOut8Application();

Out8TestFixture::Out8TestFixture()
{
    // HostTestFixture has reset the emulated hardware and the system time.
    _refState = {};
    _stepState = {};
    resetOut8Application();

    resetGlobalBcu(&bcu);
    // executeTestOnBcu resets flash, initializes transport/bus and runs setup()
    // with each case's EEPROM. Keep all telegram and output assertions there.
}
