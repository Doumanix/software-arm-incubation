/*
 *  out8_scenario.h - Small scenario cases of the out8: EEPROM image with named parameters, steps and contacts
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef OUT8_SCENARIO_H_
#define OUT8_SCENARIO_H_

#include "scenario_device.h"
#include <cstdint>
#include <vector>

// Page numbers refer to the technical documentation of the Jung 2138.10 REG (switching actuator 8-gang,
// application "Schalten RM, VK, ZF 206001"). The values of the parameters are those of the ETS product database
// of Jung for the 2138.10, application program "Schalten RM, VK, ZF 206001".

/** Time base "130 ms" (ETS value 0), the default base of all delays; time = base x factor (p. 298). */
constexpr unsigned TimeBaseMs = 130;

/** Function of an additional function (Zusatzfunktion), 2 bits per function at APP_SPECIAL_FUNC_MODE. */
enum class AdditionalFunction : uint8_t
{
    Logic = 0,            //!< "Verknüpfungsobjekt"
    Lock = 1,             //!< "Sperrobjekt"
    ForcedPositioning = 2 //!< "Zwangsstellungsobjekt"
};

/** Logic of a logic object (Verknüpfung), 2 bits per additional function at APP_SPECIAL_LOGIC_MODE. */
enum class LogicFunction : uint8_t
{
    None = 0,           //!< "keine"
    Or = 1,             //!< "ODER"
    And = 2,            //!< "UND"
    AndWithFeedback = 3 //!< "UND mit Rückführung"
};

/** Reaction to an OFF telegram with the timed function (Reaktion auf AUS-Telegramm), 1 bit per output. */
enum class OffTelegramReaction : uint8_t
{
    SwitchOff = 0, //!< "ausschalten"
    Ignore = 1     //!< "AUS-Telegramm ignorieren"
};

/** Behaviour after bus voltage return (Verhalten nach Busspannungswiederkehr), 2 bits per output. */
enum class BusVoltageReturn : uint8_t
{
    ValueBeforeFailure = 0, //!< "Wert vor Busspannungsausfall"
    OpenContact = 1,        //!< "Kontakt öffnen"
    CloseContact = 2        //!< "Kontakt schließen"
};

/**
 * @brief Parameters of the out8 for one case and the user EEPROM image built from them.
 * @details Without a setter every output is a closer (Schließer) without time function and without additional
 *          function, and keeps its value before the bus voltage failure. Outputs and additional functions are
 *          counted from 1 as in the manual. The image also holds the tables of the BCU: switching object n has the
 *          group address 1/0/n, additional object k has 1/0/(8 + k), feedback object n has 1/0/(12 + n).
 */
class Out8Parameters
{
public:
    Out8Parameters();

    /** Switch-on delay (Einschaltverzögerung) of factor x 130 ms. */
    Out8Parameters& switchOnDelay(unsigned output, uint8_t factor);
    /** Timed function (Zeitschaltfunktion): on for durationFactor x 130 ms, optionally after onDelayFactor x 130 ms. */
    Out8Parameters& timedFunction(unsigned output, uint8_t onDelayFactor, uint8_t durationFactor,
                                  OffTelegramReaction offTelegram);
    /** Additional function assigned to an output; logic is only used with AdditionalFunction::Logic. */
    Out8Parameters& additionalFunction(unsigned number, unsigned output, AdditionalFunction function,
                                       LogicFunction logic = LogicFunction::None);
    /** Relay operation normally closed contact (Relaisbetrieb Öffner). */
    Out8Parameters& opener(unsigned output);
    Out8Parameters& afterBusVoltageReturn(unsigned output, BusVoltageReturn reaction);
    /** Sets the transmit flag (Ü) of the switching object, which the ETS lets the user set besides K, S (p. 297). */
    Out8Parameters& switchingObjectTransmits(unsigned output);
    /** The feedback object of the output sends the inverted state (APP_REPORT_BACK_INVERT, 1 bit per output). */
    Out8Parameters& invertedFeedback(unsigned output);

    /** Image of the user EEPROM 0x100..0x1FF. */
    [[nodiscard]] std::vector<uint8_t> eepromImage() const;

private:
    /** Byte of the image at the address of the user EEPROM. */
    uint8_t& at(unsigned address);
    void setBits(unsigned address, unsigned shift, unsigned width, unsigned value);

    std::vector<uint8_t> image;
};

/** Group address of the switching object of an output 1..8. */
constexpr uint16_t switchingAddress(unsigned output)
{
    return groupAddress(1, 0, output);
}

/** Group address of the object of an additional function 1..4. */
constexpr uint16_t additionalAddress(unsigned number)
{
    return groupAddress(1, 0, 8 + number);
}

/**
 * @brief The out8 application on the host for one case: group telegrams in, relay contacts out.
 * @details The fixture of the case (Out8TestFixture) must exist before start().
 */
class Out8Scenario : public ScenarioDevice
{
public:
    Out8Scenario();

    /** Starts the application with the image of the parameters as after bus voltage return. */
    void start(const Out8Parameters& parameters);
    /** As start(), but the telegrams the application sends while starting stay observable. */
    void startKeepingSent(const Out8Parameters& parameters);

    /** The switching object of the output receives the value. */
    void receiveSwitching(unsigned output, unsigned value);
    /** The object of the additional function receives the value: logic or lock (1 bit), forced positioning (2 bit). */
    void receiveAdditional(unsigned number, unsigned value);

    /**
     * @brief The relay contact of the output is closed.
     * @details The 2138.10 has 8 closers (p. 293): the contact is closed while the relay driver pin of the output is
     *          high. A normally closed contact (Öffner) is a parameter of the software, not of the relay.
     */
    [[nodiscard]] bool contactClosed(unsigned output) const;

    /** Values the feedback object of the output sent since the last clearSent(). */
    [[nodiscard]] std::vector<unsigned> sentFeedback(unsigned output) const;
    /** Every feedback object sent exactly once since the last clearSent(), feedback n with bit n - 1 of values. */
    void checkFeedbackSentOnce(unsigned values) const;
};

#endif /* OUT8_SCENARIO_H_ */
