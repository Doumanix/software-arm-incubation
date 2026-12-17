/*
 *  app_main.cpp - The application's main.
 *
 *  Copyright (c) 2015 Martin Glueck <martin@mangari.org>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <config.h>
#include <sblib/ioports.h>
#include <sblib/io_pin_names.h>
#include "app_main.h"
#include "app-rol-jal.h"

#ifdef BUSFAIL
#    include <sblib/math.h>
#    include "bus_voltage.h"
#    include "app_nov_settings.h"
#    include "bus_return.h"
#endif

#ifdef BUSFAIL
    NonVolatileSetting AppNovSetting(0xEE00, 0x100);  // flash-storage for application relevant parameters
    ApplicationData AppData;
    AppCallback callback;
    AppUsrCallback usrCallback;

namespace
{
    /**
     * @brief Course of a bus voltage failure and return.
     * @details The ADC interrupt reports failure and return, the main loop takes up a return and starts the
     *          application again (@ref handleBusVoltageReturn). Both change the state only with interrupts masked
     *          in the main loop.
     */
    enum class BusReturnState : uint8_t
    {
        Running,  //!< the application runs, a failure saves the positions and stops it
        Failed,   //!< the bus voltage failed, the application is stopped
        Returned, //!< the bus voltage returned, the main loop has not taken it up yet
        Starting  //!< the main loop starts the application, also the cold start in setup()
    };

    volatile BusReturnState busReturnState = BusReturnState::Starting;
    volatile uint32_t busReturnGeneration = 0; //!< counts every failure and return the ADC interrupt reports
    uint32_t startingGeneration = 0;           //!< generation the main loop starts the application for
    int returnThresholdAD = 0;                 //!< return threshold in the unit of valueBusVoltageAD()
}
#endif

APP_VERSION("SBrol   ", "1", "11") // Don't forget to also change the build-variable sw_version

void initSerial()
{
#ifdef DEBUG_SERIAL
    serial.setRxPin(PIO2_7);
    serial.setTxPin(PIO2_8);
    serial.begin(115200);
    serial.println("rol-jal-bim112 serial debug started");
#endif
}

void printSerialBusVoltage(const unsigned int onEveryTickMs)
{
#if defined(DEBUG_SERIAL) && defined(BUSFAIL)
    if (millis() % onEveryTickMs == 0)
    {
        unsigned int valueAD = busVoltageMonitor.valueBusVoltageAD();
        unsigned int valueADConvertedTwice = callback.convertmVAD(callback.convertADmV(valueAD));
        unsigned int valuemV = callback.convertADmV(valueAD);
        int diff = int(valueAD - valueADConvertedTwice);
        serial.print("AD;");
        serial.print(valueAD);
        serial.print(";mV;");
        serial.print(valuemV);
        serial.print(";diff;");
        serial.print(diff);
        serial.println();
        delay(1); // makes sure that printSerialBusVoltage(...) is not called twice on the same SysTick
    }
#endif
}

void startBusVoltageMonitoring()
{
#ifdef BUSFAIL
    if (busVoltageMonitor.setup(VBUS_AD_PIN, VBUS_AD_CHANNEL, VBUS_ADC_SAMPLE_FREQ,
                                VBUS_THRESHOLD_FAILED, VBUS_THRESHOLD_RETURN,
                                VBUS_VOLTAGE_FAILTIME_MS, VBUS_VOLTAGE_RETURNTIME_MS,
                                &timer32_0, 0, &callback))
    {
        returnThresholdAD = callback.convertmVAD(VBUS_THRESHOLD_RETURN);
        busVoltageMonitor.enable();
        while (busVoltageMonitor.busFailed())
        {
            delay(1);
#           ifdef DEBUG
                digitalWrite(PIN_RUN, !digitalRead(PIN_RUN));
#           endif
            printSerialBusVoltage(100);
        }
#       ifdef DEBUG
            digitalWrite(PIN_RUN, 1);
#       endif
    }
#endif
}

bool recallAppData()
{
    bool result = true;
#ifdef BUSFAIL
    result = AppNovSetting.RecallAppData((unsigned char*)&AppData, sizeof(ApplicationData)); // load custom application settings
    if (!result)
    {
#   ifdef DEBUG
        digitalWrite(PIN_INFO, 1);
        delay(1000);
        digitalWrite(PIN_INFO, 0);
#   endif
    }
#endif
    return result;
}

/**
 * This function is called by the Selfbus's library main when the processor is started or reset.
 */
BcuBase* setup()
{
#ifdef DEBUG
    // Running the controller in a closed housing makes these LEDs useless - they just consume power
    // additionally at the moment the rol-jal application does not make use of these LEDs.
    pinMode(PIN_INFO, OUTPUT); // Info LED
    pinMode(PIN_RUN,  OUTPUT); // Run LED
#endif

#ifdef BUSFAIL
    bcu.setUsrCallback((UsrCallback *)&usrCallback);
#endif
    bcu.setHardwareType(currentVersion.hardwareVersion, sizeof(currentVersion.hardwareVersion));

#ifdef BUSFAIL
    // The cold start is a start of the application as after a bus voltage return: a failure while it runs makes it
    // void, the main loop takes up the following return.
    busReturnState = BusReturnState::Starting;
    startingGeneration = busReturnGeneration;
#endif
    // enable bus voltage monitoring
    startBusVoltageMonitoring();

    recallAppData();

#ifdef BUSFAIL
    initApplication(AppData.channelPositions, AppData.channelSlatPositions);
#else
    initApplication();
#endif

    bcu.begin(MANUFACTURER, currentVersion.hardwareVersion[5], APPVERSION);  // we are a MDT shutter/blind actuator, version 2.8
#ifdef BUSFAIL
    finishStart();
#endif
    return (&bcu);
}

/**
 * The main processing loop while a KNX-application is loaded
 */
void loop()
{
#ifdef BUSFAIL
    if (handleBusVoltageReturn())
    {
        return;
    }
#endif
    int objno;
    // Handle updated communication objects
    while ((objno = bcu.comObjects->nextUpdatedObject()) >= 0)
    {
        objectUpdated(objno);
    }
    // check the periodic functions of the application
    checkPeriodicFuntions();

    // Sleep up to 1 millisecond if there is nothing to do
    waitForInterrupt();
}

/**
 * The processing loop while no KNX-application is loaded
 */
void loop_noapp()
{
    // no application is loaded, make sure that all relays are off
    pinMode(PIN_PWM, OUTPUT);  // configure PWM Pin as output when application is not loaded
    digitalWrite(PIN_PWM, 1);  // set PWM Pin to high so all relays will be off
#ifdef BUSFAIL
    // Also while the application is stopped after a bus voltage failure; a start after the return sets the PWM up again
    if (handleBusVoltageReturn())
    {
        return;
    }
#endif

#ifdef HAND_ACTUATION
    if (!bcu.programmingMode())
    {
        HandActuation::testIO(&handPins[0], NO_OF_HAND_PINS, BLINK_TIME);
    }
#endif
}


void ResetDefaultApplicationData()
{
#ifdef BUSFAIL
    for(uint8_t i = 0; i < sizeof(AppData.channelPositions)/sizeof(AppData.channelPositions[0]); i++){
        AppData.channelPositions[i] = 0;
        AppData.channelSlatPositions[i] = 0;
    }
#endif
}

#ifdef BUSFAIL

namespace
{
    // The reset hook saves inside the flush with interrupts enabled, the ADC interrupt of a bus voltage failure can
    // interrupt it. Both use the same mapper, which must not be entered a second time.
    volatile bool channelPositionsSaving = false;
}

bool saveChannelPositions()
{
    if (channelPositionsSaving)
    {
        return true; // the interrupted call goes on and writes the positions
    }
    channelPositionsSaving = true;
    getChannelPositions(AppData.channelPositions, AppData.channelSlatPositions);
    const bool saved = AppNovSetting.StoreApplData((unsigned char*)&AppData, sizeof(ApplicationData));
    channelPositionsSaving = false;
    return saved;
}

bool busReturnValid()
{
    return (busReturnGeneration == startingGeneration);
}

bool busReturnRelease()
{
    if (busReturnGeneration != startingGeneration)
    {
        return false;
    }
    busReturnState = BusReturnState::Running;
    return true;
}

void finishStart()
{
    // The channels start their motors only in loop() and only after the release, a failure comes before it (no motor
    // order) or after it (saves the positions and stops as in operation)
    const uint32_t primask = busReturnLock();
    const bool released = busReturnRelease();
    busReturnUnlock(primask);
    if (!released)
    {
        // The bus voltage failed during the start, the ADC interrupt has only switched off the outputs. Stop the BCU
        // the start has begun here, not in the interrupt, which may have come inside bcu.begin().
        bcu.stopImmediately();
    }
}

/**
 * Starts the application again after a bus voltage return, in the main loop.
 */
static void restartApplication()
{
#ifdef DEBUG
    digitalWrite(PIN_RUN, 1); // switch RUN-LED ON
#endif
    //restore application settings
    if (!recallAppData()) // load custom application settings
    {
        // load default values
        ResetDefaultApplicationData();
    }
    if (!busReturnValid())
    {
        return; // failed again, the BCU is still stopped
    }
    bcu.begin(MANUFACTURER, currentVersion.hardwareVersion[5], APPVERSION);
    if (busReturnValid())
    {
        initApplication(AppData.channelPositions, AppData.channelSlatPositions);
    }
    finishStart();
}

bool handleBusVoltageReturn()
{
    // Read and take up the return in one section: a failure the ADC interrupt reports after it makes this start void.
    // A mean voltage that does not fit the return (falling again, not qualified yet) leaves the return for later.
    const uint32_t primask = busReturnLock();
    const BusReturnState state = busReturnState;
    bool takenUp = false;
    if ((state == BusReturnState::Returned) && !busVoltageMonitor.busFailed() &&
        (busVoltageMonitor.valueBusVoltageAD() > returnThresholdAD))
    {
        busReturnState = BusReturnState::Starting;
        startingGeneration = busReturnGeneration;
        takenUp = true;
    }
    busReturnUnlock(primask);

    if (takenUp)
    {
        restartApplication();
        return true;
    }
    if (state != BusReturnState::Running)
    {
        waitForInterrupt(); // the application is stopped, sleep until the next ADC or SysTick interrupt
        return true;
    }
    return false;
}

void AppCallback::BusVoltageFail()
{
    const BusReturnState state = busReturnState;
    // First make a return the main loop has not finished void, a later return starts the application anew
    busReturnGeneration = busReturnGeneration + 1;
    busReturnState = BusReturnState::Failed;
    if ((state == BusReturnState::Failed) || (state == BusReturnState::Returned))
    {
        return; // the application is stopped already, the stored positions stay
    }
    if (state == BusReturnState::Starting)
    {
        // The channels are not started yet, the stored positions stay. The main loop ends the start and stops the
        // BCU (finishStart()); a stop here could come inside bcu.begin().
        stopOutputs();
        return;
    }

    pinMode(PIN_INFO, OUTPUT); // even in non DEBUG flash Info LED to display app data storing
    digitalWrite(PIN_INFO, 1);
    // write application settings to flash
    digitalWrite(PIN_INFO, !saveChannelPositions());
    stopApplication();

#ifdef DEBUG
    digitalWrite(PIN_RUN, 0); // switch RUN-LED off, to save some power
#endif
}

void AppCallback::BusVoltageReturn()
{
    // Only report the return, the main loop starts the application (handleBusVoltageReturn())
    if (busReturnState == BusReturnState::Failed)
    {
        busReturnGeneration = busReturnGeneration + 1;
        busReturnState = BusReturnState::Returned;
    }
}

int AppCallback::convertADmV(int valueAD)
{
    // good approximation between 10 & 30V for the 4TE-ARM controller
    if (valueAD > 2150)
        return 30000;
    else if (valueAD < 872)
        return 0;
    else
    {
        float valueADSquared = sq(valueAD);
        return      0.00000857674926702488f*valueADSquared*valueAD + // a*x^3
                   -0.0310784307851376f*valueADSquared +             // b*x^2
                   47.7234335386816f*valueAD +                       // c*x
               -14253.9303808124f;                                   // d
    }
    /*
     *  4TE ARM-Controller coefficients found with following measurements:
     *  ---------------------
     *  | Bus mV  ADC-Value |
     *  ---------------------
     *  |  9542    872      |
     *  | 10043    920      |
     *  | 11047   1017      |
     *  | 12008   1108      |
     *  | 13013   1202      |
     *  | 14012   1293      |
     *  | 15044   1382      |
     *  | 16024   1465      |
     *  | 17024   1545      |
     *  | 18012   1615      |
     *  | 19031   1686      |
     *  | 20044   1749      |
     *  | 20959   1801      |
     *  | 22003   1854      |
     *  | 23001   1901      |
     *  | 23987   1945      |
     *  | 24979   1985      |
     *  | 25999   2022      |
     *  | 26978   2055      |
     *  | 28006   2087      |
     *  | 29009   2115      |
     *  | 29873   2140      |
     *  | 30184   2150      |
     *  ---------------------
     *
    */
}

int AppCallback::convertmVAD(int valuemV)
{
    // good approximation between 10 & 30V for the 4TE-ARM controller
    if (valuemV >= 30184)
        return 2150;
    else if (valuemV < 9542)
        return 0;
    else

    return   -0.00000214162532145905f*sq(valuemV) + // a*x^2
              0.146795202310839f*valuemV +          // b*x
           -339.582791686125f;                      // c
    /*
     *  4TE ARM-Controller coefficients found with following measurements:
     *  ---------------------
     *  | Bus mV  ADC-Value |
     *  ---------------------
     *  |  9542    872      |
     *  | 10043    920      |
     *  | 11047   1017      |
     *  | 12008   1108      |
     *  | 13013   1202      |
     *  | 14012   1293      |
     *  | 15044   1382      |
     *  | 16024   1465      |
     *  | 17024   1545      |
     *  | 18012   1615      |
     *  | 19031   1686      |
     *  | 20044   1749      |
     *  | 20959   1801      |
     *  | 22003   1854      |
     *  | 23001   1901      |
     *  | 23987   1945      |
     *  | 24979   1985      |
     *  | 25999   2022      |
     *  | 26978   2055      |
     *  | 28006   2087      |
     *  | 29009   2115      |
     *  | 29873   2140      |
     *  | 30184   2150      |
     *  ---------------------
     *
    */
}

void AppUsrCallback::Notify(UsrCallbackType type)
{
    switch (type)
    {
        case UsrCallbackType::reset : // Reset after an ETS-application download or simple @ref APCI_BASIC_RESTART_PDU
            saveChannelPositions();
            break;

        default :
            break;
    }
}

#endif /* BUSFAIL */

