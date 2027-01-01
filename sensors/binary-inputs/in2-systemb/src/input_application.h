/*
 *  input_application.h - Application of the input device: start-up, inputs and the object "In operation".
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_INPUT_APPLICATION_H_
#define IN2_SYSTEMB_INPUT_APPLICATION_H_

#include "blind_function.h"
#include "config.h"
#include "counter_backup.h"
#include "counter_function.h"
#include "dim_function.h"
#include "dim_steps_function.h"
#include "input_channel.h"
#include "led_function.h"
#include "logic_function.h"
#include "parameters.h"
#include "scene_function.h"
#include "sequence_function.h"
#include "short_long_function.h"
#include "switch_function.h"
#include "switch_pair_function.h"
#include "tap_function.h"
#include "value_function.h"
#include "value_shift_function.h"
#include "value_state_function.h"
#include "value_toggle_function.h"

#include <sblib/timeout.h>
#include <sblib/usr_callback.h>

/**
 * @brief The application the ETS loads into the device.
 * @details It sends nothing as long as the ETS has not loaded a valid application (ApplicationParameters). The
 *          parameters are read when the application runs for the first time after the start or a download, the start-up
 *          delay begins then.
 *
 *          The counts of the counting inputs are kept over a power failure, a restart and a download (CounterBackup).
 *          They are saved in the flash from the loop and, as a UsrCallback, before the firmware restarts.
 */
class InputApplication : public UsrCallback
{
public:
    explicit InputApplication(SYSTEMB& bcuInstance);

    /// The device starts: forgets all state but the counts saved in the flash, the parameters are read when the
    /// application runs
    void begin();

    /// Runs the application, call it in every loop while the application is running
    void loop();

    /// The application does not run, e.g. during a download: the parameters are read again when it runs
    void stop();

    /// Saves the counts before the firmware restarts (UsrCallbackType::reset), the bus is paused then
    void Notify(UsrCallbackType type) override;

private:
    /// Reads the parameters if that is not done; false while there is no valid application
    bool configureOnce();
    /// Starts the application when the start-up delay is over; false until then
    bool startOnce();
    void configure();
    void start();
    void pollInputs();
    [[nodiscard]] Edge pollInput(uint8_t channel);
    [[nodiscard]] bool contactClosed(uint8_t channel) const;
    void pollLeds();
    void routeUpdatedObjects();
    void routeLogicObject(int object);
    void readContacts(ContactStates& closed) const;
    void evaluateLogics(const ContactStates& changed);
    void sendInOperation();
    /// Saves the changed counts when it is due, one flash operation in a pass
    void saveCounters();

    SYSTEMB& bcu;
    ApplicationParameters parameters;
    bool configured = false;       //!< the parameters are read
    bool started = false;          //!< the start-up delay is over
    bool readToggleStatus = false; //!< request the status objects of toggling, dimming and blind inputs after the start
    bool readLogicInputs = false;  //!< request the external objects of the logics after the start
    Timeout startupDelay;
    Timeout operationCycle;
    uint32_t operationCycleMs = 0;
    CounterBackup counterBackup;
    InputChannel inputs[CHANNEL_COUNT];
    LedFunction leds[CHANNEL_COUNT];
    SwitchFunction switches[CHANNEL_COUNT];
    DimFunction dimmers[CHANNEL_COUNT];
    DimStepsFunction dimSteps[CHANNEL_COUNT];
    BlindFunction blinds[CHANNEL_COUNT];
    CounterFunction counters[CHANNEL_COUNT];
    SceneFunction scenes[CHANNEL_COUNT];
    SequenceFunction sequences[CHANNEL_COUNT];
    ShortLongFunction shortLongs[CHANNEL_COUNT];
    SwitchPairFunction switchPairs[CHANNEL_COUNT];
    TapFunction taps[CHANNEL_COUNT];
    ValueFunction values[CHANNEL_COUNT];
    ValueShiftFunction valueShifts[CHANNEL_COUNT];
    ValueStateFunction valueStates[CHANNEL_COUNT];
    ValueToggleFunction valueToggles[CHANNEL_COUNT];
    LogicFunction logics[LOGIC_COUNT];
};

#endif /* IN2_SYSTEMB_INPUT_APPLICATION_H_ */
