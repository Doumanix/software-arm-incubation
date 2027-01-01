/*
 *  led_function.h - The function "LED output" of an input: the pin drives an LED that shows a 1 bit object.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_LED_FUNCTION_H_
#define IN2_SYSTEMB_LED_FUNCTION_H_

#include "parameters.h"

#include <sblib/eib/com_objects.h>
#include <sblib/timeout.h>

#include <cstdint>

/**
 * @brief The function "LED output" of one channel: the pin is an output that drives an LED, the channel has no contact.
 * @details The object 0 of the channel (1 bit, receive only) says whether the LED is driven: at the value 1 or at the
 *          value 0 ("Output active at"). A driven LED shines, blinks or gives one pulse ("LED behaviour"). As long as
 *          the object has not received a value, the LED is off or gives a short pulse in a cycle ("Behaviour on
 *          undefined object state"). The value is undefined after the start and after every download, the start-up
 *          delay does not hold the LED back. The channel sends nothing, its lock object is not used. A code of a
 *          parameter that is not known, or an object that is not a 1 bit object, keeps the LED off.
 *
 *          A driven LED is a high level of the push-pull pin. The pin becomes an output with the function, at a low
 *          level, and is an input again when the channel has another function after a download.
 */
class LedFunction
{
public:
    /**
     * @brief Reads the parameters of @p channel; the pin becomes an output if the channel has this function.
     * @param comObjectsInstance  the group objects of the device
     * @param parameters  the loaded parameters
     * @param channel     the channel, from 0
     * @param ledPin      the pin of the channel
     */
    void configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters, uint8_t channel,
                   int ledPin);

    /// The device starts: the pins are inputs after a reset, the function has no pin yet
    void begin();

    /// The application does not run: the LED is off and the object has no value, call it in every loop without
    /// application
    void stop();

    /// Runs the blinking and the pulses, call it in every loop while the application runs
    void poll();

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

    /// true if the channel has this function: it has no contact then
    [[nodiscard]] bool selected() const { return isSelected; }

private:
    /// What the LED does now
    enum class Phase : uint8_t
    {
        Idle,         //!< the LED has its level, nothing runs
        UndefinedOn,  //!< short pulse of the undefined state: on
        UndefinedOff, //!< short pulse of the undefined state: pause
        BlinkOn,      //!< blinking: on
        BlinkOff,     //!< blinking: off
        PulseOn       //!< pulse: on
    };

    [[nodiscard]] bool readSettings(const ApplicationParameters& parameters, uint8_t channel);
    void light(bool on);
    void startPhase(Phase newPhase, uint32_t durationMs);
    void followBlink(bool driven);
    void followPulse(bool driven);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    int pin = 0;
    bool isSelected = false;     //!< the channel has this function
    bool outputPin = false;      //!< this class made the pin an output and has not given it back
    bool valid = false;          //!< the parameters and the object are usable, else the LED stays off
    bool activeAtOne = true;     //!< "Output active at": the value 1 drives the LED
    bool undefinedPulse = false; //!< "short flashing pulse" on an undefined object state
    uint8_t behaviour = 0;       //!< "LED behaviour"
    Phase phase = Phase::Idle;
    Timeout phaseTimer;
};

#endif /* IN2_SYSTEMB_LED_FUNCTION_H_ */
