/*
 * in16.h
 *
 *  Created on: 17.07.2014
 *      Author: glueck
 */

#ifndef IN16_H_
#define IN16_H_

#include "host_test.h"

/** @brief Restores the emulated power-on state before each application case. */
struct In16TestFixture : HostTestFixture
{
    In16TestFixture();
};

#endif /* IN16_H_ */
