/*
 *  fixture.cpp - Resets the emulated power-on state before each test case
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8.h"
#include "app_out8.h"
#ifdef BI_STABLE
#   include "outputsBiStable.h"
#else
#   include "outputs.h"
#endif
#include "catch.hpp"

Out8TestFixture::Out8TestFixture()
{
    // HostTestFixture has reset the emulated hardware and the system time.
    _refState = {};
    _stepState = {};

    // As the device on a bus voltage failure: stop the application of the case before, its delays included. The
    // case starts it again through setup() and initApplication(), as on bus voltage return. A delay is a deadline in
    // system time, which was just set back to 0: left running, it would expire in this case ("OUT8 - A running delay
    // ends with the case" shows it).
    stopApplication();
    // A lock outlives that (Outputs::begin() keeps it), so a case must release every lock it sets.
    for (unsigned channel = 0; channel < NO_OF_CHANNELS; channel++)
    {
        INFO("output " << channel + 1 << " is still locked by the case before");
        REQUIRE_FALSE(relays.blocked(channel));
    }

    resetGlobalBcu(&bcu);
    // executeTestOnBcu resets flash, initializes transport/bus and runs setup()
    // with each case's EEPROM. Keep all telegram and output assertions there.
}
