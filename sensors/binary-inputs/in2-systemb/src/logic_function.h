/*
 *  logic_function.h - One of the logic functions of the device: contacts and external objects, one output.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_LOGIC_FUNCTION_H_
#define IN2_SYSTEMB_LOGIC_FUNCTION_H_

#include "config.h"
#include "parameters.h"
#include "value_field.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/// The debounced state of the contacts of the device: true if the contact is closed
using ContactStates = bool[CHANNEL_COUNT];

/**
 * @brief One logic of the device, as the ETS has loaded it.
 * @details The logic combines the debounced contacts of the device (one per input: 2, 4 or 6) and two external
 *          objects with AND or OR, as the octets of the parameter segment say. It knows nothing of the functions of
 *          the channels: a contact counts whatever its channel does.
 *          The objects of a logic (numbers relative to its first object): 0 and 1 the external objects A and B, 2 the
 *          output.
 *
 *          A logic that is not set to AND or OR, has a setting this class does not know or has no input stays silent:
 *          it does not send, does not write its output and does not request its inputs.
 *
 *          The sending condition 3 is for an output that is a 2 bit or 1 octet object (forced control, scene or
 *          value): it sends the value for the result 1 when the result changes from 0 to 1 and nothing else, does not
 *          invert the result and does not write the object when nothing is sent.
 *
 *          Every evaluation, by a contact, a telegram on an external object or the start, runs through evaluate().
 *          The result of the start is not sent. A 1 bit output object holds the value for the result (not the result)
 *          after the start and, with the sending condition 0, after every evaluation. With the other conditions only
 *          sending writes it, so it holds the value that was sent last.
 */
class LogicFunction
{
public:
    /// Number of the external objects of a logic
    static constexpr uint8_t EXTERNAL_COUNT = 2;
    /// Number of results: 0 and 1
    static constexpr uint8_t RESULT_COUNT = 2;

    /**
     * @brief Reads the parameters of @p logic and sets the external objects to their preallocation.
     * @param comObjects  the group objects of the device
     * @param parameters  the loaded parameters
     * @param logic       the logic, from 0
     */
    void configure(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t logic);

    /**
     * @brief The start-up delay is over: forms the first result, which is not sent.
     * @param closed  the state of the contacts
     */
    void start(const ContactStates& closed);

    /**
     * @brief Contacts changed in this pass of the loop: evaluates once if one of them is an input of the logic.
     * @param closed   the state of the contacts after the change
     * @param changed  the contacts that changed
     */
    void contactsChanged(const ContactStates& closed, const ContactStates& changed);

    /// Requests the active external objects from the bus, call it once after start()
    void requestInputs();

    /// The bus updated the object @p logicObject of the logic (a number relative to its first object)
    void objectUpdated(uint8_t logicObject);

private:
    /// What causes an evaluation
    enum class Cause : uint8_t
    {
        Start, //!< the first result, nothing is sent
        Input  //!< a contact or an external object, which is an input of the logic, was changed or received a telegram
    };

    [[nodiscard]] static bool knownSendCondition(uint8_t sendCondition);
    [[nodiscard]] static bool knownContactMode(uint8_t mode);
    [[nodiscard]] static bool knownExternalMode(uint8_t mode);
    [[nodiscard]] bool hasInput() const;
    [[nodiscard]] bool externalActive(uint8_t index) const;
    [[nodiscard]] bool externalValue(uint8_t index) const;
    [[nodiscard]] static uint8_t resultIndex(bool result);
    [[nodiscard]] bool combine() const;
    [[nodiscard]] bool sendsFor(Cause cause, bool changed, bool newResult) const;
    void configureOutput(const ApplicationParameters& parameters, uint8_t logic);
    void configureExternals();
    void evaluate(Cause cause);
    [[nodiscard]] bool storesValue(Cause cause) const;
    void storeValue(bool newResult);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    bool active = false;       //!< the logic has a setting this class knows and an input: otherwise it stays silent
    bool storesResult = false; //!< the output is a 1 bit object: the logic writes the value for the result into it
    bool outputBits[RESULT_COUNT] = {}; //!< the lowest bit of the value for the result 0 and 1
    bool started = false;               //!< the start-up delay is over
    bool andOperation = false;
    bool invertOutput = false;
    uint8_t sendCondition = 0;
    uint8_t contactModes[CHANNEL_COUNT] = {};
    uint8_t externalModes[EXTERNAL_COUNT] = {};
    ContactStates contactClosed = {};
    bool lastResult = false;
    ValueField outputValues[RESULT_COUNT]; //!< what the output sends for the result 0 and 1
};

#endif /* IN2_SYSTEMB_LOGIC_FUNCTION_H_ */
