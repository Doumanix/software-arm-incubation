/*
 *  app_main.h - The application's main header file.
 *
 *  Copyright (c) 2024 Oliver Stefan <o.stefan252@googlemail.com>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef INC_APP_MAIN_H_
#define INC_APP_MAIN_H_

#ifdef BUSFAIL
#    include <sblib/usr_callback.h>
#    include "bus_voltage.h"
#    include "app_nov_settings.h"
#    include "channel.h"
#endif



#ifdef BUSFAIL
typedef struct ApplicationData {
    short channelPositions[CHANNEL_COUNT];
    short channelSlatPositions[CHANNEL_COUNT];
} ApplicationData;

class AppCallback: public BusVoltageCallback {
public:
    virtual void BusVoltageFail();
    virtual void BusVoltageReturn();
    virtual int convertADmV(int valueAD);
    virtual int convertmVAD(int valuemV);
};

class AppUsrCallback: public UsrCallback {
public:
    virtual void Notify(UsrCallbackType type);
};

/**
 * @brief Takes up a bus voltage return the ADC interrupt has reported and starts the application again.
 * @details Called first in loop() and loop_noapp(). While the application is stopped it sleeps until the next
 *          interrupt.
 * @return true if the loop shall skip its body this time: the application was started again or is stopped
 */
bool handleBusVoltageReturn();

/**
 * @brief Ends a start of the application (setup() or after a return): releases the channels, or stops the BCU if the
 *        bus voltage failed during the start.
 */
void finishStart();
#endif


#endif /* INC_APP_MAIN_H_ */
