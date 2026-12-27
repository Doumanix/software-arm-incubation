/*
 *  in2_fixture.cpp - Fixture of the in2-systemb host tests.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_fixture.h"

#include <sblib/eibSYSTEMB.h>

#include <new>

extern SYSTEMB bcu;

In2TestFixture::In2TestFixture()
{
    // HostTestFixture has reset the emulated hardware and the system time. host_test.h has no resetGlobalBcu() for
    // SYSTEM B, so the global BCU of the application is built again. The memory of the first one is not freed.
    bcu.~SYSTEMB();
    new (&bcu) SYSTEMB();
}
