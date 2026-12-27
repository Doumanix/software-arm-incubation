/*
 *  in2_fixture.h - Fixture of the in2-systemb host tests.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_TEST_FIXTURE_H_
#define IN2_TEST_FIXTURE_H_

#include "host_test.h"

/// Restores the emulated power-on state and a new global BCU before each test case
struct In2TestFixture : HostTestFixture
{
    In2TestFixture();
};

#endif /* IN2_TEST_FIXTURE_H_ */
