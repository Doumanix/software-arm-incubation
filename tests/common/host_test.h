/*
 *  host_test.h - Common base of the host tests of the applications
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef HOST_TEST_H_
#define HOST_TEST_H_

#include "protocol.h"

/**
 * @brief Base of the fixture of an application case. Restores the emulated hardware and the system time
 *        of the power-on state, once at the case boundary, including after a Catch REQUIRE abort.
 * @details The fixture of the test project derives from it and resets in its constructor the state of the
 *          application and then the global BCU of the application with @ref resetGlobalBcu.
 */
struct HostTestFixture
{
    HostTestFixture();
};

/**
 * @brief Restores the global BCU1 of an application, reusing the allocations it owns.
 * @details Reconstructs only allocation-free subobjects, preserving the bus callback and its reference to
 *          that same BCU. @ref executeTestOnBcu resets the flash, initializes transport and bus and runs
 *          setup() with the EEPROM of the case.
 *
 * @param currentBcu - the global BCU of the application
 */
void resetGlobalBcu(BCU1* currentBcu);

/**
 * @brief Restores the global BCU of an application, BCU2 or MASK0701 only, as @ref resetGlobalBcu(BCU1*).
 * @details Reconstructs the com objects as ComObjectsBCU2, the type BCU2 and MASK0701 create.
 *
 * @param currentBcu - the global BCU of the application
 */
void resetGlobalBcu(BCU2* currentBcu);

// MASK0705 and SYSTEMB create com objects of their own type, which the BCU2 overload would replace
// by ComObjectsBCU2; add an overload for them when a test project needs it.
void resetGlobalBcu(MASK0705* currentBcu) = delete;
void resetGlobalBcu(SYSTEMB* currentBcu) = delete;

/**
 * @brief Moves the bus out of Bus::INIT after setup() of the application and removes the rate limit of the
 *        group telegrams. Call it from the setup function of a test case.
 *
 * @param currentBcu - the BCU the test case runs on
 */
void startBusAfterSetup(BcuDefault* currentBcu);

/**
 * @brief Runs the BCU loop until a pending group telegram is queued for sending.
 * @details A step of a test case runs the application loop once. BcuDefault::loop() queues at most one
 *          group telegram, and ComObjects::sendNextGroupTelegram() moves its scan start index one object
 *          further on every call without a pending telegram, so a pending com object can need up to
 *          objectCount() calls until it is found. The sblib the test cases were generated with restarted the
 *          scan at object 0 instead. This runs the BCU loop as the main loop of the target does between two
 *          bus events. The step function then runs loop() of the application.
 *
 * @param currentBcu - the global BCU of the application
 */
void loopBcuUntilTelegramQueued(BcuDefault* currentBcu);

/**
 * @brief Runs a test case on the given BCU. Defined in src/protocol.cpp of the sblib-test project; older
 *        sblib versions, e.g. an old ../software-arm-lib or SB_PATH_TO_SBLIB_REPO, do not declare it in protocol.h.
 * @details An application test must run on the global @ref bcu of the application. executeTest()
 *          creates a BCU instance of its own, which the application logic does not use, so the
 *          application would not see any telegram of the test case.
 *
 * @param currentBcu - the BCU to run the test case on
 * @param tc - the test case to run
 */
void executeTestOnBcu(BcuDefault* currentBcu, Test_Case* tc);

#endif /* HOST_TEST_H_ */
