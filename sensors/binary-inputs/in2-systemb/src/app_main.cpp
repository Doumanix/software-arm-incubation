/*
 *  app_main.cpp - Push button interface with 2, 4 or 6 inputs, SYSTEM B (mask 07B0h), for the RP2350.
 *
 *  Uses the main() of the sblib: setup() once, then bcu.loop() and loop() or loop_noapp(). The ETS loads the
 *  application (see README.md); the device does nothing until a valid application is loaded.
 *
 *  PIN_RUN blinks slowly while the application runs, fast otherwise.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "config.h"
#include "input_application.h"

#include <sblib/digital_pin.h>
#include <sblib/eibSYSTEMB.h>
#include <sblib/io_pin_names.h>
#include <sblib/timeout.h>

namespace
{
    constexpr unsigned int BLINK_RUNNING_MS = 1000;
    constexpr unsigned int BLINK_NO_APPLICATION_MS = 200;

    Timeout blinkTimeout;
} // namespace

SYSTEMB bcu = SYSTEMB();

static InputApplication application(bcu);

/**
 * @brief Toggles PIN_RUN every @p periodMs milliseconds.
 */
static void blink(const unsigned int periodMs)
{
    if (blinkTimeout.expired())
    {
        digitalWrite(PIN_RUN, !digitalRead(PIN_RUN));
        blinkTimeout.start(periodMs);
    }
}

BcuBase* setup()
{
    pinMode(PIN_RUN, OUTPUT);
    bcu.begin(MANUFACTURER_ID, APPLICATION_NUMBER, APPLICATION_VERSION);
    bcu.setHardwareType(HARDWARE_TYPE, HARDWARE_TYPE_SIZE);
    application.begin();
    blinkTimeout.start(1);
    return &bcu;
}

void loop()
{
    application.loop();
    blink(BLINK_RUNNING_MS);
}

void loop_noapp()
{
    application.stop();
    blink(BLINK_NO_APPLICATION_MS);
}
