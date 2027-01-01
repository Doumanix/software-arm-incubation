/*
 *  in2_fixture.cpp - Fixture of the in2-systemb host tests.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_fixture.h"

#include <sblib/eibSYSTEMB.h>

#include "iap_emu.h"

#include <cstring>
#include <new>

extern SYSTEMB bcu;

namespace
{
    constexpr uint8_t FLASH_BLANK = 0xFF; //!< the value of an erased flash octet
} // namespace

In2TestFixture::In2TestFixture()
{
    // HostTestFixture has reset the emulated hardware and the system time. host_test.h has no resetGlobalBcu() for
    // SYSTEM B, so the global BCU of the application is built again. The memory of the first one is not freed.
    bcu.~SYSTEMB();
    new (&bcu) SYSTEMB();

    // The flash is the only thing that outlives a device: a case never sees what another one left in it
    IAP_Init_Flash(FLASH_BLANK);
    iap_program_log_count = 0;
    iap_fail_countdown = 0;
    iap_fail_all = false;
    memset(iap_calls, 0, sizeof(iap_calls));
}
