/*
 *  parameter_image.cpp - The parameter segment of the ETS product as the tests build it.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "parameter_image.h"

#include <cstddef>

namespace
{
    constexpr unsigned int OCTET_BITS = 8;
    constexpr uint16_t LOW_OCTET_Msk = 0x00FF;

    // Values of the parameters of a channel, from the parameter list of the ETS product
    constexpr uint8_t MAIN_TYPE_SWITCH = 0;
    constexpr uint8_t MAIN_TYPE_DIMMING = 1;
    constexpr uint8_t MAIN_TYPE_BLINDS = 2;
    constexpr uint8_t SUB_TYPE_DIM_SINGLE = 0;
    constexpr uint8_t SUB_TYPE_DIM_THRESHOLD = 8;
    constexpr uint8_t SUB_TYPE_PAIR_DARKER = 1;
    constexpr uint8_t SUB_TYPE_PAIR_BRIGHTER = 2;
    constexpr uint8_t DEFAULT_DARKER_COMMAND = 1;
    constexpr uint8_t DEFAULT_BRIGHTER_COMMAND = 9;
    constexpr uint8_t DEFAULT_DIM_THRESHOLD = 127;
    constexpr uint8_t SUB_TYPE_SINGLE_EDGE = 29;
    constexpr uint8_t SUB_TYPE_BOTH_EDGES = 15;
    constexpr uint8_t TRIGGER_OPENING = 0;
    constexpr uint8_t TRIGGER_CLOSING = 1;
    constexpr uint8_t VALUE_TYPE_TOGGLE = 2;
    constexpr uint8_t VALUE_TYPE_SWITCH = 4;
    constexpr uint8_t ADDITIONAL_NONE = 255;
    /// The time octets the ETS writes when the additional object of switching or toggling is set
    constexpr uint16_t NO_LONG_KEYPRESS_TIME = 0x8000;
    constexpr uint8_t ADDITIONAL_SWITCH_SAME = 4;
    constexpr uint8_t ADDITIONAL_SWITCH_INVERTED = 14;
    constexpr uint8_t ADDITIONAL_TOGGLE_INVERTED = 30;
    constexpr uint8_t ADDITIONAL_TOGGLE_FIXED = 31;
    constexpr uint8_t SUB_TYPE_STATE = 5;
    constexpr uint8_t SUB_TYPE_STATE_DELAYED_CLOSED = 8;
    constexpr uint8_t SUB_TYPE_STATE_DELAYED_OPEN = 9;
    constexpr uint8_t SUB_TYPE_STATE_DELAYED_BOTH = 10;
    constexpr uint8_t VALUE_TYPE_CLOSED_SENDS = 5;
    constexpr uint8_t VALUE_TYPE_NOTHING = 8;
    constexpr uint8_t OPTION_CYCLIC = 0x01;               //!< bit 7 of the octet at the offset OPTIONS
    constexpr uint8_t OPTION_CYCLIC_TIMER = 0x02;         //!< bit 6, set together with bit 7 by the ETS
    constexpr uint8_t OPTION_SEND_CLOSED_AT_START = 0x04; //!< bit 5
    constexpr uint8_t OPTION_SEND_OPEN_AT_START = 0x08;   //!< bit 4
    constexpr uint8_t LOCK_NONE = 255;
    constexpr uint8_t LOCK_SENDS_CLOSED = 1;
    constexpr uint8_t LOCK_SENDS_OPEN = 2;
    constexpr uint8_t LOCK_STOPS_CYCLE = 4;
    constexpr uint8_t OBJECT_TYPE_SAME = 11;
    constexpr uint8_t OBJECT_TYPE_INVERTED = 12;
    constexpr uint8_t MAIN_TYPE_SCENE = 3;
    constexpr uint8_t SUB_TYPE_SCENE_RECALL = 0;
    constexpr uint8_t SUB_TYPE_SCENE_RECALL_OR_SAVE = 1;
    constexpr uint8_t SUB_TYPE_SCENE_RECALL_BOTH_EDGES = 3;
    constexpr uint8_t SUB_TYPE_SCENE_SAVE_BOTH_EDGES = 4;
    constexpr uint8_t TRIGGER_BOTH_EDGES = 2;
    constexpr uint8_t SUB_TYPE_VALUES_SINGLE_EDGE = 29;
    constexpr uint8_t SUB_TYPE_VALUES_BOTH_EDGES = 4;
    constexpr uint8_t SUB_TYPE_VALUES_PAIR_FIRST = 25;
    constexpr uint8_t SUB_TYPE_VALUES_PAIR_SECOND = 26;
    constexpr uint8_t MAIN_TYPE_VALUES = 0;
    constexpr uint32_t VALUE_FIELD_SIZE = 4;     //!< the octets of the field of a value
    constexpr uint8_t VALUE_FIELD_UNUSED = 0xEE; //!< fills what the value does not use: it must not be read

    // The function "Sequence": main type, setting and the octets of the steps, from the parameter list of the product
    constexpr uint8_t SUB_TYPE_SEQUENCE = 6;

    // The function "LED output" leaves the octets of the other functions at the defaults of the product
    constexpr uint8_t LED_SELECTED = 1;
    constexpr uint8_t LED_MAIN_TYPE = 255;
    constexpr uint8_t DEFAULT_SUB_TYPE_FIRST_INPUTS = 0x1D; //!< of the inputs 0 and 1
    constexpr uint8_t DEFAULT_SUB_TYPE_OTHER_INPUTS = 0x05;
    constexpr uint8_t DEFAULT_OPTIONS = 0x40;
    constexpr uint8_t DEFAULT_TRIGGER = 1;
    constexpr uint8_t FIRST_INPUTS = 2;
    constexpr uint32_t SEQUENCE_TYPE_OFFSETS[SEQUENCE_STEPS] = {20, 21, 22, 23};
    constexpr uint32_t SEQUENCE_VALUE_OFFSETS[SEQUENCE_STEPS] = {4, 8, 12, 16};
    constexpr uint32_t SEQUENCE_DELAY_OFFSETS[SEQUENCE_STEPS] = {40, 42, 28, 26};
    /// What the octet of the type of a step holds as long as the step is not active: the defaults of the product
    constexpr uint8_t SEQUENCE_TYPE_DEFAULTS[SEQUENCE_STEPS] = {4, 1, 0, 255};

    // Octets inside the parameters of a logic
    constexpr uint32_t LOGIC_SEND_CONDITION = 1;
    constexpr uint32_t LOGIC_INVERT = 2;
    constexpr uint32_t LOGIC_CONTACT_A = 3;
    constexpr uint32_t LOGIC_CONTACT_B = 4;
    constexpr uint32_t LOGIC_EXTERNAL_B = 1;    //!< behind the setting of the external object A
    constexpr uint32_t LOGIC_VALUE_FOR_ONE = 1; //!< behind the value for the result 0

    /// The value type of a contact state: @p sends, or "nothing" if the state sends nothing
    uint8_t valueTypeOf(const StateValue value, const uint8_t sends)
    {
        if (value == StateValue::Nothing)
        {
            return VALUE_TYPE_NOTHING;
        }
        return sends;
    }

    uint8_t triggerValue(const Trigger when)
    {
        if (when == Trigger::Closing)
        {
            return TRIGGER_CLOSING;
        }
        return TRIGGER_OPENING;
    }
} // namespace

ParameterImage::ParameterImage() :
    content(ParameterOffset::SEGMENT_SIZE, 0)
{
    setWord(ParameterOffset::STARTUP_DELAY, DEFAULT_STARTUP_DELAY_S);
    setOctet(ParameterOffset::DEBOUNCE_TIME, DEFAULT_DEBOUNCE_TIME_MS);
    setWord(ParameterOffset::LONG_KEYPRESS_BASIC, DEFAULT_LONG_KEYPRESS_TIME);
    setOctet(ParameterOffset::DEVICE_TYPE, VARIANT_DEVICE_TYPE);
    for (uint8_t channel = 0; channel < VARIANT_INPUTS; channel++)
    {
        setChannelOctet(channel, ChannelOffset::LOCK, LOCK_NONE);
    }
    // The logics are not active in the defaults of the product, the output sends the value 1 for the result 1
    for (uint8_t logic = 0; logic < ParameterOffset::LOGIC_COUNT; logic++)
    {
        setLogic(logic, LogicSetup{LogicCode::OPERATION_OFF, LogicCode::SEND_NEVER});
    }
}

void ParameterImage::setLed(const uint8_t channel, const LedSetup& setup)
{
    uint8_t subType = DEFAULT_SUB_TYPE_OTHER_INPUTS;
    if (channel < FIRST_INPUTS)
    {
        subType = DEFAULT_SUB_TYPE_FIRST_INPUTS;
    }
    setChannelOctet(channel, ChannelOffset::SUB_TYPE, subType);
    setChannelOctet(channel, ChannelOffset::OPTIONS, DEFAULT_OPTIONS);
    setChannelOctet(channel, ChannelOffset::TRIGGER, DEFAULT_TRIGGER);

    setChannelOctet(channel, ChannelOffset::LED_SELECTION, LED_SELECTED);
    setChannelOctet(channel, ChannelOffset::MAIN_TYPE, LED_MAIN_TYPE);
    setChannelOctet(channel, ChannelOffset::LED_ACTIVE_AT, setup.activeAt);
    setChannelOctet(channel, ChannelOffset::LED_BEHAVIOUR, setup.behaviour);
    setChannelOctet(channel, ChannelOffset::LED_UNDEFINED, setup.undefined);
}

void ParameterImage::setLogic(const uint8_t logic, const LogicSetup& setup)
{
    const uint32_t start = ParameterOffset::LOGICS + logic * ParameterOffset::LOGIC_SIZE;
    setOctet(start, setup.operation);
    setOctet(start + LOGIC_SEND_CONDITION, setup.sendCondition);
    setOctet(start + LOGIC_INVERT, setup.invertOutput);
    setOctet(start + LOGIC_CONTACT_A, setup.contactA);
    setOctet(start + LOGIC_CONTACT_B, setup.contactB);
    const uint32_t externals = ParameterOffset::LOGIC_EXTERNALS + logic * ParameterOffset::LOGIC_EXTERNALS_SIZE;
    setOctet(externals, setup.externalA);
    setOctet(externals + LOGIC_EXTERNAL_B, setup.externalB);
    const uint32_t values = ParameterOffset::LOGIC_VALUES + logic * ParameterOffset::LOGIC_VALUES_SIZE;
    setOctet(values, setup.valueForZero);
    setOctet(values + LOGIC_VALUE_FOR_ONE, setup.valueForOne);
}

void ParameterImage::setLogicContact(const uint8_t logic, const uint8_t input, const uint8_t code)
{
    setOctet(ParameterOffset::LOGICS + logic * ParameterOffset::LOGIC_SIZE + LOGIC_CONTACT_A + input, code);
}

void ParameterImage::setOctet(const uint32_t offset, const uint8_t value)
{
    content.at(offset) = value;
}

void ParameterImage::setWord(const uint32_t offset, const uint16_t value)
{
    setOctet(offset, static_cast<uint8_t>(value >> OCTET_BITS));
    setOctet(offset + 1, static_cast<uint8_t>(value & LOW_OCTET_Msk));
}

static void setAdditionalTime(ParameterImage& image, const uint8_t channel, const bool additionalObject)
{
    uint16_t time = 0;
    if (additionalObject)
    {
        time = NO_LONG_KEYPRESS_TIME;
    }
    image.setChannelWord(channel, ChannelOffset::TIME, time);
}

void ParameterImage::setSwitch(const uint8_t channel, const Trigger when, const bool value,
                               const AdditionalObject additional)
{
    setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
    setChannelOctet(channel, ChannelOffset::SUB_TYPE, SUB_TYPE_SINGLE_EDGE);
    setChannelOctet(channel, ChannelOffset::TRIGGER, triggerValue(when));
    setChannelOctet(channel, ChannelOffset::VALUE_TYPE, VALUE_TYPE_SWITCH);
    setChannelOctet(channel, ChannelOffset::SWITCH_VALUE, value);

    uint8_t additionalType = ADDITIONAL_NONE;
    if (additional == AdditionalObject::SameValue)
    {
        additionalType = ADDITIONAL_SWITCH_SAME;
    }
    else if (additional == AdditionalObject::Inverted)
    {
        additionalType = ADDITIONAL_SWITCH_INVERTED;
    }
    setChannelOctet(channel, ChannelOffset::ADDITIONAL_TYPE, additionalType);
    setAdditionalTime(*this, channel, additional != AdditionalObject::None);
}

void ParameterImage::setToggle(const uint8_t channel, const Trigger when, const AdditionalObject additional)
{
    setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
    setChannelOctet(channel, ChannelOffset::SUB_TYPE, SUB_TYPE_SINGLE_EDGE);
    setChannelOctet(channel, ChannelOffset::TRIGGER, triggerValue(when));
    setChannelOctet(channel, ChannelOffset::VALUE_TYPE, VALUE_TYPE_TOGGLE);

    uint8_t additionalType = ADDITIONAL_NONE;
    if ((additional == AdditionalObject::FixedOn) || (additional == AdditionalObject::FixedOff))
    {
        additionalType = ADDITIONAL_TOGGLE_FIXED;
        setChannelOctet(channel, ChannelOffset::ADDITIONAL_VALUE, additional == AdditionalObject::FixedOn);
    }
    else if (additional == AdditionalObject::Inverted)
    {
        additionalType = ADDITIONAL_TOGGLE_INVERTED;
    }
    setChannelOctet(channel, ChannelOffset::ADDITIONAL_TYPE, additionalType);
    setAdditionalTime(*this, channel, additional != AdditionalObject::None);
}

void ParameterImage::setToggleBothEdges(const uint8_t channel, const AdditionalObject additional)
{
    setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
    setChannelOctet(channel, ChannelOffset::SUB_TYPE, SUB_TYPE_BOTH_EDGES);

    uint8_t objectType = 0;
    if (additional == AdditionalObject::SameValue)
    {
        objectType = OBJECT_TYPE_SAME;
    }
    else if (additional == AdditionalObject::Inverted)
    {
        objectType = OBJECT_TYPE_INVERTED;
    }
    setChannelOctet(channel, ChannelOffset::OBJECT_TYPE, objectType);
}

void ParameterImage::setSendState(const uint8_t channel, const SendStateSetup& setup)
{
    setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);

    uint8_t subType = SUB_TYPE_STATE;
    if (setup.delay == StateDelay::Closing)
    {
        subType = SUB_TYPE_STATE_DELAYED_CLOSED;
    }
    else if (setup.delay == StateDelay::Opening)
    {
        subType = SUB_TYPE_STATE_DELAYED_OPEN;
    }
    else if (setup.delay == StateDelay::Both)
    {
        subType = SUB_TYPE_STATE_DELAYED_BOTH;
    }
    setChannelOctet(channel, ChannelOffset::SUB_TYPE, subType);
    setChannelWord(channel, ChannelOffset::DELAY_TIME, setup.delaySeconds);

    setChannelOctet(channel, ChannelOffset::CLOSED_VALUE, setup.closed == StateValue::On);
    setChannelOctet(channel, ChannelOffset::CLOSED_VALUE_TYPE, valueTypeOf(setup.closed, VALUE_TYPE_CLOSED_SENDS));
    setChannelOctet(channel, ChannelOffset::SWITCH_VALUE, setup.open == StateValue::On);
    setChannelOctet(channel, ChannelOffset::VALUE_TYPE, valueTypeOf(setup.open, VALUE_TYPE_SWITCH));

    uint8_t options = 0;
    if (setup.cycleSeconds != 0)
    {
        options |= OPTION_CYCLIC | OPTION_CYCLIC_TIMER;
    }
    if (setup.sendClosedAtStart)
    {
        options |= OPTION_SEND_CLOSED_AT_START;
    }
    if (setup.sendOpenAtStart)
    {
        options |= OPTION_SEND_OPEN_AT_START;
    }
    setChannelOctet(channel, ChannelOffset::OPTIONS, options);
    setChannelWord(channel, ChannelOffset::TIME, setup.cycleSeconds);

    uint8_t objectType = 0;
    if (setup.additional == AdditionalObject::SameValue)
    {
        objectType = OBJECT_TYPE_SAME;
    }
    else if (setup.additional == AdditionalObject::Inverted)
    {
        objectType = OBJECT_TYPE_INVERTED;
    }
    setChannelOctet(channel, ChannelOffset::OBJECT_TYPE, objectType);
}

void ParameterImage::setLock(const uint8_t channel, const LockBehaviour behaviour)
{
    uint8_t lock = 0;
    if (behaviour == LockBehaviour::SendClosed)
    {
        lock = LOCK_SENDS_CLOSED;
    }
    else if (behaviour == LockBehaviour::SendOpen)
    {
        lock = LOCK_SENDS_OPEN;
    }
    else if (behaviour == LockBehaviour::NoActionCycleStops)
    {
        lock = LOCK_STOPS_CYCLE;
    }
    setChannelOctet(channel, ChannelOffset::LOCK, lock);
}

void ParameterImage::truncate(const uint32_t size)
{
    content.resize(size);
}

void ParameterImage::setChannelOctet(const uint8_t channel, const uint32_t offset, const uint8_t value)
{
    setOctet(ParameterOffset::CHANNELS + channel * ParameterOffset::CHANNEL_SIZE + offset, value);
}

void ParameterImage::setChannelWord(const uint8_t channel, const uint32_t offset, const uint16_t value)
{
    setWord(ParameterOffset::CHANNELS + channel * ParameterOffset::CHANNEL_SIZE + offset, value);
}

void ParameterImage::setBlinds(const uint8_t channel, const uint8_t subType)
{
    setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_BLINDS);
    setChannelOctet(channel, ChannelOffset::SUB_TYPE, subType);
}

void ParameterImage::setDimming(const uint8_t channel, const DimInput input)
{
    const uint8_t mainType = MAIN_TYPE_DIMMING;
    uint8_t subType = SUB_TYPE_DIM_SINGLE;
    if (input == DimInput::SingleThreshold)
    {
        subType = SUB_TYPE_DIM_THRESHOLD;
        setChannelOctet(channel, ChannelOffset::DIM_THRESHOLD, DEFAULT_DIM_THRESHOLD);
    }
    else if (input == DimInput::PairBrighter)
    {
        subType = SUB_TYPE_PAIR_BRIGHTER;
    }
    else if (input == DimInput::PairDarker)
    {
        subType = SUB_TYPE_PAIR_DARKER;
    }

    setChannelOctet(channel, ChannelOffset::MAIN_TYPE, mainType);
    setChannelOctet(channel, ChannelOffset::SUB_TYPE, subType);
    setChannelOctet(channel, ChannelOffset::DARKER_COMMAND, DEFAULT_DARKER_COMMAND);
    setChannelOctet(channel, ChannelOffset::BRIGHTER_COMMAND, DEFAULT_BRIGHTER_COMMAND);
}

void ParameterImage::setScene(const uint8_t channel, const SceneMode mode, const Trigger when, const uint8_t scene,
                              const uint16_t time)
{
    uint8_t subType = SUB_TYPE_SCENE_RECALL;
    uint8_t trigger = triggerValue(when);
    if (mode == SceneMode::RecallBothEdges)
    {
        subType = SUB_TYPE_SCENE_RECALL_BOTH_EDGES;
        trigger = TRIGGER_BOTH_EDGES;
    }
    else if (mode == SceneMode::RecallOrSave)
    {
        subType = SUB_TYPE_SCENE_RECALL_OR_SAVE;
    }
    else if (mode == SceneMode::SaveBothEdges)
    {
        subType = SUB_TYPE_SCENE_SAVE_BOTH_EDGES;
        trigger = TRIGGER_BOTH_EDGES;
    }

    setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SCENE);
    setChannelOctet(channel, ChannelOffset::SUB_TYPE, subType);
    setChannelOctet(channel, ChannelOffset::TRIGGER, trigger);
    setChannelOctet(channel, ChannelOffset::SCENE_NUMBER, scene);
    setChannelWord(channel, ChannelOffset::TIME, time);
}

static void setValueField(ParameterImage& image, const uint8_t channel, const uint32_t typeOffset,
                          const uint32_t valueOffset, const ValueSetup& value)
{
    image.setChannelOctet(channel, typeOffset, value.type);
    for (uint32_t index = 0; index < VALUE_FIELD_SIZE; index++)
    {
        uint8_t octet = VALUE_FIELD_UNUSED;
        if (index < value.octets.size())
        {
            octet = value.octets[index];
        }
        image.setChannelOctet(channel, valueOffset + index, octet);
    }
}

void ParameterImage::setValues(const uint8_t channel, const ValueEdges when, const ValueSetup& value)
{
    uint8_t subType = SUB_TYPE_VALUES_SINGLE_EDGE;
    if (when == ValueEdges::Both)
    {
        subType = SUB_TYPE_VALUES_BOTH_EDGES;
    }
    setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_VALUES);
    setChannelOctet(channel, ChannelOffset::SUB_TYPE, subType);
    setChannelOctet(channel, ChannelOffset::TRIGGER, TRIGGER_CLOSING);
    if (when == ValueEdges::Opening)
    {
        setChannelOctet(channel, ChannelOffset::TRIGGER, TRIGGER_OPENING);
    }
    setValueField(*this, channel, ChannelOffset::VALUE_TYPE, ChannelOffset::VALUE, value);
}

void ParameterImage::setAdditionalValue(const uint8_t channel, const ValueSetup& value, const uint16_t time)
{
    setChannelWord(channel, ChannelOffset::TIME, time);
    setValueField(*this, channel, ChannelOffset::ADDITIONAL_TYPE, ChannelOffset::ADDITIONAL_VALUE, value);
}

void ParameterImage::setValuePair(const Trigger when, const ValueSetup& first, const ValueSetup& second)
{
    setChannelOctet(0, ChannelOffset::MAIN_TYPE, MAIN_TYPE_VALUES);
    setChannelOctet(1, ChannelOffset::MAIN_TYPE, MAIN_TYPE_VALUES);
    setChannelOctet(0, ChannelOffset::SUB_TYPE, SUB_TYPE_VALUES_PAIR_FIRST);
    setChannelOctet(1, ChannelOffset::SUB_TYPE, SUB_TYPE_VALUES_PAIR_SECOND);
    setChannelOctet(0, ChannelOffset::TRIGGER, triggerValue(when));
    setValueField(*this, 0, ChannelOffset::VALUE_TYPE, ChannelOffset::VALUE, first);
    setValueField(*this, 0, ChannelOffset::SECOND_VALUE_TYPE, ChannelOffset::SECOND_VALUE, second);
}

void ParameterImage::setValuePairAdditional(const uint16_t time, const ValueSetup& first, const ValueSetup& second)
{
    setChannelWord(0, ChannelOffset::TIME, time);
    setValueField(*this, 0, ChannelOffset::ADDITIONAL_TYPE, ChannelOffset::ADDITIONAL_VALUE, first);
    setValueField(*this, 0, ChannelOffset::SECOND_ADDITIONAL_TYPE, ChannelOffset::SECOND_ADDITIONAL_VALUE, second);
}

void ParameterImage::setValuesByState(const uint8_t channel, const ValueSetup& closed, const ValueSetup& open,
                                      const SendStateSetup& timing)
{
    setSendState(channel, timing); // the settings of sending the contact state are those of the values as well
    setValueField(*this, channel, ChannelOffset::CLOSED_VALUE_TYPE, ChannelOffset::CLOSED_VALUE, closed);
    setValueField(*this, channel, ChannelOffset::VALUE_TYPE, ChannelOffset::VALUE, open);
}

void ParameterImage::setShortLong(const uint8_t channel, const ShortLongSetup& setup)
{
    setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
    setChannelOctet(channel, ChannelOffset::SUB_TYPE, setup.subType);
    setChannelOctet(channel, ChannelOffset::TRIGGER, triggerValue(setup.trigger));
    setChannelWord(channel, ChannelOffset::TIME, setup.time);
    setValueField(*this, channel, ChannelOffset::VALUE_TYPE, ChannelOffset::VALUE, setup.shortAction);
    setValueField(*this, channel, ChannelOffset::ADDITIONAL_TYPE, ChannelOffset::ADDITIONAL_VALUE, setup.longAction);
}

void ParameterImage::setShortLongPair(const ShortLongPairSetup& setup)
{
    setChannelOctet(0, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
    setChannelOctet(1, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
    setChannelOctet(0, ChannelOffset::SUB_TYPE, setup.firstSubType);
    setChannelOctet(1, ChannelOffset::SUB_TYPE, setup.secondSubType);
    setChannelOctet(0, ChannelOffset::TRIGGER, triggerValue(setup.trigger));
    setChannelWord(0, ChannelOffset::TIME, setup.time);
    setValueField(*this, 0, ChannelOffset::VALUE_TYPE, ChannelOffset::VALUE, setup.firstShort);
    setValueField(*this, 0, ChannelOffset::SECOND_VALUE_TYPE, ChannelOffset::SECOND_VALUE, setup.secondShort);
    setValueField(*this, 0, ChannelOffset::ADDITIONAL_TYPE, ChannelOffset::ADDITIONAL_VALUE, setup.firstLong);
    setValueField(*this, 0, ChannelOffset::SECOND_ADDITIONAL_TYPE, ChannelOffset::SECOND_ADDITIONAL_VALUE,
                  setup.secondLong);
}

void ParameterImage::setSequence(const uint8_t channel, const uint8_t trigger, const SequenceSetup& steps)
{
    setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_VALUES);
    setChannelOctet(channel, ChannelOffset::SUB_TYPE, SUB_TYPE_SEQUENCE);
    setChannelOctet(channel, ChannelOffset::TRIGGER, trigger);
    for (uint8_t step = 0; step < SEQUENCE_STEPS; step++)
    {
        setChannelOctet(channel, SEQUENCE_TYPE_OFFSETS[step], SEQUENCE_TYPE_DEFAULTS[step]);
        if (steps[step].active)
        {
            setValueField(*this, channel, SEQUENCE_TYPE_OFFSETS[step], SEQUENCE_VALUE_OFFSETS[step], steps[step].value);
        }
        setChannelWord(channel, SEQUENCE_DELAY_OFFSETS[step], steps[step].delaySeconds);
    }
}
