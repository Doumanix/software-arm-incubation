/*
 *  logic_function.cpp - One of the logic functions of the device: contacts and external objects, one output.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "logic_function.h"

namespace
{
    // Octets of the parameters of a logic (logic n counts from 0)
    constexpr uint32_t LOGIC_START = 1580;                              //!< first octet of the logic parameters
    constexpr uint32_t LOGIC_SIZE = 51;                                 //!< distance of the parameters of two logics
    constexpr uint32_t EXTERNAL_START = 1615;                           //!< first octet of the external objects
    constexpr uint32_t EXTERNAL_SIZE = 53;                              //!< distance of two logics, not LOGIC_SIZE
    constexpr uint32_t OUTPUT_VALUE_START = 1988;                       //!< first octet of the values of the output
    constexpr uint32_t OUTPUT_VALUE_SIZE = LogicFunction::RESULT_COUNT; //!< the values for the result 0 and 1

    // Octets inside the parameters of a logic
    constexpr uint32_t OPERATION_OFFSET = 0;
    constexpr uint32_t SEND_CONDITION_OFFSET = 1;
    constexpr uint32_t INVERT_OFFSET = 2;
    constexpr uint32_t CONTACT_FIRST_OFFSET = 3; //!< the setting of the contact of the first channel, then the second

    constexpr uint8_t OPERATION_OR = 0;
    constexpr uint8_t OPERATION_AND = 1;
    constexpr uint8_t INVERT_YES = 1;

    // The sending conditions
    constexpr uint8_t SEND_NEVER = 0;       //!< the result is in the object, nothing is sent
    constexpr uint8_t SEND_ON_INPUT = 1;    //!< with every telegram or contact change of an input
    constexpr uint8_t SEND_ON_CHANGE = 2;   //!< when the result changes
    constexpr uint8_t SEND_SCENE_VALUE = 3; //!< the output (2 bit or 1 octet) sends a value when the result becomes 1
    constexpr uint8_t SEND_ONLY_ZERO = 5;   //!< when the result changes to 0
    constexpr uint8_t SEND_ONLY_ONE = 6;    //!< when the result changes to 1

    // The settings of a contact
    constexpr uint8_t CONTACT_OFF = 0;
    constexpr uint8_t CONTACT_CLOSED_IS_ONE = 1;
    constexpr uint8_t CONTACT_CLOSED_IS_ZERO = 2;

    // The settings of an external object: bit 7 gives the preallocation 1
    constexpr uint8_t EXTERNAL_OFF = 0;
    constexpr uint8_t EXTERNAL_NORMAL = 1;
    constexpr uint8_t EXTERNAL_INVERTED = 2;
    constexpr uint8_t EXTERNAL_PREALLOCATION_ONE_Msk = 0x80;

    constexpr uint8_t OBJECT_VALUE_Msk = 0x01; //!< the bit of a 1 bit object

    constexpr uint8_t RESULT_ONE = 1;    //!< index of the result 1 and its value
    constexpr uint8_t NO_VALUE_TYPE = 0; //!< no type of ValueField: the value is not sent

    // Objects of a logic
    constexpr uint8_t OBJECT_OUTPUT = 2;

    /// The type of the value the output sends when the result becomes 1: 2 bit or 1 octet, nothing else
    uint8_t sceneValueType(const ComType outputType)
    {
        if (outputType == BIT_2)
        {
            return ValueField::TYPE_BIT_2;
        }
        if (outputType == BYTE_1)
        {
            return ValueField::TYPE_OCTET_1;
        }
        return NO_VALUE_TYPE;
    }

    /// What AND and OR need to know of the active inputs: whether one of them is 1, whether all of them are
    struct InputSum
    {
        bool anyOne = false;
        bool allOnes = true;

        void add(const bool value)
        {
            if (value)
            {
                anyOne = true;
                return;
            }
            allOnes = false;
        }
    };
} // namespace

bool LogicFunction::knownSendCondition(const uint8_t condition)
{
    return (condition == SEND_NEVER) || (condition == SEND_ON_INPUT) || (condition == SEND_ON_CHANGE) ||
           (condition == SEND_SCENE_VALUE) || (condition == SEND_ONLY_ZERO) || (condition == SEND_ONLY_ONE);
}

bool LogicFunction::knownContactMode(const uint8_t mode)
{
    return (mode == CONTACT_OFF) || (mode == CONTACT_CLOSED_IS_ONE) || (mode == CONTACT_CLOSED_IS_ZERO);
}

bool LogicFunction::knownExternalMode(const uint8_t mode)
{
    const uint8_t setting = mode & static_cast<uint8_t>(~EXTERNAL_PREALLOCATION_ONE_Msk);
    return (setting == EXTERNAL_OFF) || (setting == EXTERNAL_NORMAL) || (setting == EXTERNAL_INVERTED);
}

void LogicFunction::configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters,
                              const uint8_t logic)
{
    comObjects = &comObjectsInstance;
    firstObject = OBJECT_LOGIC_FIRST + logic * OBJECTS_PER_LOGIC;
    active = false;
    started = false;
    lastResult = false;
    storesResult = false;
    for (bool& bit: outputBits)
    {
        bit = false;
    }
    for (ValueField& value: outputValues)
    {
        value.clear();
    }

    const uint32_t start = LOGIC_START + logic * LOGIC_SIZE;
    const uint8_t operation = parameters.octet(start + OPERATION_OFFSET);
    sendCondition = parameters.octet(start + SEND_CONDITION_OFFSET);
    invertOutput = parameters.octet(start + INVERT_OFFSET) == INVERT_YES;
    andOperation = operation == OPERATION_AND;
    bool known = ((operation == OPERATION_OR) || (operation == OPERATION_AND)) && knownSendCondition(sendCondition);
    for (uint8_t channel = 0; channel < CHANNEL_COUNT; channel++)
    {
        contactModes[channel] = parameters.octet(start + CONTACT_FIRST_OFFSET + channel);
        known = known && knownContactMode(contactModes[channel]);
    }
    const uint32_t externalStart = EXTERNAL_START + logic * EXTERNAL_SIZE;
    for (uint8_t index = 0; index < EXTERNAL_COUNT; index++)
    {
        externalModes[index] = parameters.octet(externalStart + index);
        known = known && knownExternalMode(externalModes[index]);
    }
    if (!known || !hasInput())
    {
        return;
    }

    active = true;
    configureOutput(parameters, logic);
    configureExternals();
}

void LogicFunction::configureOutput(const ApplicationParameters& parameters, const uint8_t logic)
{
    // The descriptor of the output object alone says its type, the parameters do not
    const ComType outputType = comObjects->objectType(firstObject + OBJECT_OUTPUT);
    const uint32_t start = OUTPUT_VALUE_START + logic * OUTPUT_VALUE_SIZE;
    if (sendCondition == SEND_SCENE_VALUE)
    {
        // Only the value for the result 1 is sent, as a scene, a value or a forced control
        outputValues[RESULT_ONE].configureConstant(sceneValueType(outputType), parameters.octet(start + RESULT_ONE));
        return;
    }
    if (outputType != BIT_1)
    {
        return; // only a 1 bit object takes the result
    }
    for (uint8_t result = 0; result < RESULT_COUNT; result++)
    {
        const uint8_t octet = parameters.octet(start + result);
        outputValues[result].configureConstant(ValueField::TYPE_BIT_1, octet);
        outputBits[result] = (octet & OBJECT_VALUE_Msk) != 0;
    }
    storesResult = true;
}

void LogicFunction::configureExternals()
{
    for (uint8_t index = 0; index < EXTERNAL_COUNT; index++)
    {
        if (!externalActive(index))
        {
            continue;
        }
        uint8_t* octet = comObjects->objectValuePtr(firstObject + index);
        if (octet != nullptr)
        {
            *octet = (externalModes[index] & EXTERNAL_PREALLOCATION_ONE_Msk) != 0;
        }
    }
}

uint8_t LogicFunction::resultIndex(const bool result)
{
    return static_cast<uint8_t>(result); // false: 0, true: 1
}

bool LogicFunction::hasInput() const
{
    for (const uint8_t mode: contactModes)
    {
        if (mode != CONTACT_OFF)
        {
            return true;
        }
    }
    for (uint8_t index = 0; index < EXTERNAL_COUNT; index++)
    {
        if (externalActive(index))
        {
            return true;
        }
    }
    return false;
}

bool LogicFunction::externalActive(const uint8_t index) const
{
    return (externalModes[index] & static_cast<uint8_t>(~EXTERNAL_PREALLOCATION_ONE_Msk)) != EXTERNAL_OFF;
}

bool LogicFunction::externalValue(const uint8_t index) const
{
    const bool value = (comObjects->objectRead(firstObject + index) & OBJECT_VALUE_Msk) != 0;
    const uint8_t setting = externalModes[index] & static_cast<uint8_t>(~EXTERNAL_PREALLOCATION_ONE_Msk);
    if (setting == EXTERNAL_INVERTED)
    {
        return !value;
    }
    return value;
}

void LogicFunction::start(const ContactStates& closed)
{
    if (!active)
    {
        return;
    }
    started = true;
    for (uint8_t channel = 0; channel < CHANNEL_COUNT; channel++)
    {
        contactClosed[channel] = closed[channel];
    }
    evaluate(Cause::Start);
}

void LogicFunction::requestInputs()
{
    if (!active || !started)
    {
        return;
    }
    for (uint8_t index = 0; index < EXTERNAL_COUNT; index++)
    {
        if (externalActive(index))
        {
            comObjects->requestObjectRead(firstObject + index);
        }
    }
}

void LogicFunction::contactsChanged(const ContactStates& closed, const ContactStates& changed)
{
    if (!active || !started)
    {
        return;
    }
    bool inputChanged = false;
    for (uint8_t channel = 0; channel < CHANNEL_COUNT; channel++)
    {
        contactClosed[channel] = closed[channel];
        if (changed[channel] && (contactModes[channel] != CONTACT_OFF))
        {
            inputChanged = true;
        }
    }
    if (inputChanged)
    {
        evaluate(Cause::Input);
    }
}

void LogicFunction::objectUpdated(const uint8_t logicObject)
{
    // A telegram during the start-up delay only replaces the preallocation, the start evaluates it
    if (!active || !started || (logicObject >= EXTERNAL_COUNT) || !externalActive(logicObject))
    {
        return;
    }
    evaluate(Cause::Input);
}

bool LogicFunction::combine() const
{
    InputSum sum;
    for (uint8_t channel = 0; channel < CHANNEL_COUNT; channel++)
    {
        if (contactModes[channel] == CONTACT_CLOSED_IS_ONE)
        {
            sum.add(contactClosed[channel]);
        }
        else if (contactModes[channel] == CONTACT_CLOSED_IS_ZERO)
        {
            sum.add(!contactClosed[channel]);
        }
    }
    for (uint8_t index = 0; index < EXTERNAL_COUNT; index++)
    {
        if (externalActive(index))
        {
            sum.add(externalValue(index));
        }
    }

    bool result = sum.anyOne;
    if (andOperation)
    {
        result = sum.allOnes;
    }
    if (invertOutput && (sendCondition != SEND_SCENE_VALUE))
    {
        return !result;
    }
    return result;
}

bool LogicFunction::sendsFor(const Cause cause, const bool changed, const bool newResult) const
{
    if (cause == Cause::Start)
    {
        return false;
    }
    switch (sendCondition)
    {
        case SEND_ON_INPUT:
            return true;
        case SEND_ON_CHANGE:
            return changed;
        case SEND_ONLY_ZERO:
            return changed && !newResult;
        case SEND_SCENE_VALUE:
        case SEND_ONLY_ONE:
            return changed && newResult;
        default:
            return false;
    }
}

void LogicFunction::evaluate(const Cause cause)
{
    const bool newResult = combine();
    const bool changed = newResult != lastResult;
    lastResult = newResult;
    if (sendsFor(cause, changed, newResult))
    {
        // The output sends the value of the parameters for the result, not the result itself
        outputValues[resultIndex(newResult)].send(*comObjects, firstObject + OBJECT_OUTPUT);
        return;
    }
    if (storesValue(cause))
    {
        storeValue(newResult);
    }
}

bool LogicFunction::storesValue(const Cause cause) const
{
    // Only the start and the sending condition 0 write the object without sending: a telegram that is waiting to be
    // sent reads the value of the object when it goes out, a write in between would change it
    return storesResult && ((cause == Cause::Start) || (sendCondition == SEND_NEVER));
}

void LogicFunction::storeValue(const bool newResult)
{
    // The value for the result is set without a request to send, a read request finds it there
    uint8_t* octet = comObjects->objectValuePtr(firstObject + OBJECT_OUTPUT);
    if (octet != nullptr)
    {
        *octet = outputBits[resultIndex(newResult)];
    }
}
