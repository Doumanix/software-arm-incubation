/*
 *  direct_io_build.h - Makes the unchanged app_main.cpp of in8-bcu1 build with DIRECT_IO
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef DIRECT_IO_BUILD_H_
#define DIRECT_IO_BUILD_H_

// The MCUXpresso test project builds the application with DIRECT_IO, the input pins the test
// cases drive. app_main.cpp always defines IN8_24V_2TE, whose LED functions use sblib/spi.h and
// ioState, both only declared without DIRECT_IO. Provide both for app_main.cpp only; the LED
// shift register is not part of the tests.
#include <sblib/spi.h>

static unsigned int ioState;

#endif /* DIRECT_IO_BUILD_H_ */
