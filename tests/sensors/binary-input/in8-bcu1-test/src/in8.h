/*
 * in8.h
 *
 *  Created on: 17.07.2014
 *      Author: glueck
 *  Copyright (c) 2026 Doumanix <doumanix@gmx.de>
 */

#ifndef IN8_H_
#define IN8_H_

#include "protocol.h"
#include "host_test.h"

typedef struct
{
    unsigned int inputs;
} In8TestState;

/** @brief Restores the emulated power-on state before each application case. */
struct In8TestFixture : HostTestFixture
{
    In8TestFixture();
};

extern In8TestState _refState;
extern In8TestState _stepState;

void _gatherState (In8TestState * state, In8TestState * refState);
void _loop(In8TestState * refState);
void _afterSetup(Telegram* tel, uint16_t telCount);
void _afterSetupResetInputs(Telegram* tel, uint16_t telCount);

void _input1Set(In8TestState * refState);
void _input1Clear(In8TestState * refState);
void _input2Set(In8TestState * refState);
void _input2Clear(In8TestState * refState);
void _input3Set(In8TestState * refState);
void _input3Clear(In8TestState * refState);
void _input4Set(In8TestState * refState);
void _input4Clear(In8TestState * refState);
void _input5Set(In8TestState * refState);
void _input5Clear(In8TestState * refState);
void _input6Set(In8TestState * refState);
void _input6Clear(In8TestState * refState);
void _resetInputs(void);

#endif /* IN8_H_ */
