/*
 *  parameter_image.h - The parameter segment of the ETS product as the tests build it.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_TEST_PARAMETER_IMAGE_H_
#define IN2_TEST_PARAMETER_IMAGE_H_

#include "variant_table.h"

#include <cstdint>
#include <vector>

/// Offsets of the parameter segment, from the parameter list of the ETS product
namespace ParameterOffset
{
    constexpr uint32_t SEGMENT_SIZE = 2008;
    constexpr uint32_t STARTUP_DELAY = 0;    //!< 16 bit, seconds
    constexpr uint32_t DEBOUNCE_TIME = 2;    //!< 8 bit, milliseconds
    constexpr uint32_t LONG_KEYPRESS_BASIC = 4; //!< 16 bit, time for the long keypress of all inputs
    constexpr uint32_t OPERATION_CYCLE = 8;  //!< 16 bit, minutes, 0: not cyclic
    constexpr uint32_t START_OPTIONS = 2004; //!< bit 6 (value 02h): request the status for toggling
    constexpr uint32_t DEVICE_TYPE = 2006;   //!< the device of the image, VARIANT_DEVICE_TYPE
    constexpr uint32_t CHANNELS = 12;        //!< first channel
    constexpr uint32_t CHANNEL_SIZE = 48;
    constexpr uint32_t LOGICS = 1580; //!< first logic: operation, sending condition, invert, contacts
    constexpr uint32_t LOGIC_SIZE = 51;
    constexpr uint32_t LOGIC_EXTERNALS = 1615; //!< first logic: the settings of the external objects A and B
    constexpr uint32_t LOGIC_EXTERNALS_SIZE = 53;
    constexpr uint32_t LOGIC_VALUES = 1988; //!< first logic: the values the output sends for the result 0 and 1
    constexpr uint32_t LOGIC_VALUES_SIZE = 2;
    constexpr uint8_t LOGIC_COUNT = 8;
    constexpr uint8_t START_READ_LOGIC_INPUTS = 0x01;  //!< bit 7 of START_OPTIONS: request the external objects
    constexpr uint8_t START_READ_TOGGLE_STATUS = 0x02; //!< bit 6 of START_OPTIONS
} // namespace ParameterOffset

/// Offsets inside the parameters of a channel, from the parameter list of the ETS product
namespace ChannelOffset
{
    constexpr uint32_t MAIN_TYPE = 1;          //!< 0: the function "Switch"
    constexpr uint32_t SUB_TYPE = 3;           //!< the setting of the function
    constexpr uint32_t SWITCH_VALUE = 4;       //!< value that switching sends, the open contact sends
    constexpr uint32_t CLOSED_VALUE = 8;       //!< value the closed contact sends
    constexpr uint32_t ADDITIONAL_VALUE = 16;  //!< value of the additional object of a toggling input
    constexpr uint32_t VALUE_TYPE = 20;        //!< what the object sends: fixed value or toggled value
    constexpr uint32_t CLOSED_VALUE_TYPE = 21; //!< whether the closed contact sends
    constexpr uint32_t ADDITIONAL_TYPE = 23;   //!< the additional object of switching and toggling on one edge
    constexpr uint32_t TIME = 30;              //!< 16 bit: group control time, cycle (seconds)
    constexpr uint32_t OPTIONS = 32;           //!< bit field: cyclic sending, the action after bus power return
    constexpr uint32_t DELAY_TIME = 36;        //!< 16 bit, seconds
    constexpr uint32_t LOCK = 44;              //!< the action when the lock begins (contact state), 255: none
    constexpr uint32_t OBJECT_TYPE = 33;       //!< the additional object of toggling on both edges
    constexpr uint32_t DIM_THRESHOLD = 40;     //!< dimming: the status of the dim value below which brighter
    constexpr uint32_t TRIGGER = 38;           //!< the contact change that triggers
    constexpr uint32_t DARKER_COMMAND = 4;     //!< dimming: the dim command "darker"
    constexpr uint32_t BRIGHTER_COMMAND = 8;   //!< dimming: the dim command "brighter"
    constexpr uint32_t SCENE_NUMBER = 4;       //!< scene: the number on the bus, 0 is scene 1
    constexpr uint32_t VALUE = 4;              //!< values: the field of the value, VALUE_TYPE is its type
    constexpr uint32_t SECOND_VALUE = 8;       //!< values of a pair: the value of the second input
    constexpr uint32_t SECOND_VALUE_TYPE = 21; //!< values of a pair: its type
    constexpr uint32_t SECOND_ADDITIONAL_VALUE = 12; //!< values of a pair: the additional value of the second input
    constexpr uint32_t SECOND_ADDITIONAL_TYPE = 22;  //!< values of a pair: its type
    constexpr uint32_t EXTRA_LONG_CODE = 34;         //!< group control: the action of the extra long keypress
    constexpr uint32_t SECOND_EXTRA_LONG_CODE = 35;  //!< group control of a pair: that of the second input
    constexpr uint32_t EXTRA_LONG_TIME = 36;         //!< group control: time for the extra long keypress, 0: none
    constexpr uint32_t LED_SELECTION = 0;            //!< "LED output": 1 with the main type 255, else 0
    constexpr uint32_t LED_ACTIVE_AT = 4;            //!< "LED output": the value of the object that drives the LED
    constexpr uint32_t LED_BEHAVIOUR = 8;            //!< "LED output": steady, blinking or pulse
    constexpr uint32_t LED_UNDEFINED = 12;           //!< "LED output": the LED as long as the object has no value
} // namespace ChannelOffset

/// The octet that names the type of a value of the function "Values" (offset VALUE_TYPE and the like)
namespace ValueType
{
    constexpr uint8_t ONE_BIT = 14;
    constexpr uint8_t TWO_BITS = 15;
    constexpr uint8_t ONE_OCTET = 16;
    constexpr uint8_t TWO_OCTETS_FLOAT = 18;    //!< DPT 9
    constexpr uint8_t TWO_OCTETS_UNSIGNED = 19; //!< DPT 7
    constexpr uint8_t THREE_OCTETS = 20;        //!< RGB or HSV
} // namespace ValueType

/// A value of the function "Values": the octet with its type and the octets of its field, as the ETS writes them
struct ValueSetup
{
    uint8_t type;
    std::vector<uint8_t> octets; //!< from the first octet of the field; the other octets of the field are not used
};

/// The contact changes that send a value of one input
enum class ValueEdges : uint8_t
{
    Closing,
    Opening,
    Both
};

/// The octet at ChannelOffset::TRIGGER of the function "Sequence": the contact change that starts it
namespace SequenceTrigger
{
    constexpr uint8_t OPENING = 0;
    constexpr uint8_t CLOSING = 1;
    constexpr uint8_t BOTH = 2;
} // namespace SequenceTrigger

/// A step of the function "Sequence": whether it is active, its value and its delay
struct SequenceStep
{
    bool active;
    ValueSetup value;      //!< type and field of the value, not used if the step is not active
    uint16_t delaySeconds; //!< pure seconds, 0 to 65535; the ETS does not write it again if the step is not active
};

/// The four steps of a sequence
constexpr uint8_t SEQUENCE_STEPS = 4;
using SequenceSetup = std::array<SequenceStep, SEQUENCE_STEPS>;

/// Codes of the parameters of the logics, from the parameter list of the ETS product
namespace LogicCode
{
    constexpr uint8_t OPERATION_OR = 0;
    constexpr uint8_t OPERATION_AND = 1;
    constexpr uint8_t OPERATION_OFF = 255; //!< the default of the product: the logic is not active

    constexpr uint8_t SEND_NEVER = 0;       //!< not automatic
    constexpr uint8_t SEND_ON_INPUT = 1;    //!< on input telegram or contact change
    constexpr uint8_t SEND_ON_CHANGE = 2;   //!< on change of the output
    constexpr uint8_t SEND_SCENE_VALUE = 3; //!< the output is a scene, a value or a forced control
    constexpr uint8_t SEND_ONLY_ZERO = 5;   //!< on change of the output, only "0"
    constexpr uint8_t SEND_ONLY_ONE = 6;    //!< on change of the output, only "1"

    constexpr uint8_t CONTACT_OFF = 0;
    constexpr uint8_t CONTACT_CLOSED_IS_ONE = 1;
    constexpr uint8_t CONTACT_CLOSED_IS_ZERO = 2;

    constexpr uint8_t EXTERNAL_OFF = 0;
    constexpr uint8_t EXTERNAL_NORMAL = 1;                //!< preallocation "0"
    constexpr uint8_t EXTERNAL_INVERTED = 2;              //!< preallocation "0"
    constexpr uint8_t EXTERNAL_NORMAL_PREALLOCATED = 129; //!< preallocation "1"
    constexpr uint8_t EXTERNAL_INVERTED_PREALLOCATED = 130;
} // namespace LogicCode

/// The settings of one logic: the octets the ETS writes for it
struct LogicSetup
{
    uint8_t operation = LogicCode::OPERATION_OR;
    uint8_t sendCondition = LogicCode::SEND_ON_CHANGE;
    bool invertOutput = false;
    uint8_t contactA = LogicCode::CONTACT_OFF; //!< the contact of the first input of the device
    uint8_t contactB = LogicCode::CONTACT_OFF; //!< the contact of the second input
    uint8_t externalA = LogicCode::EXTERNAL_OFF;
    uint8_t externalB = LogicCode::EXTERNAL_OFF;
    uint8_t valueForZero = 0; //!< the octet of the value the output sends for the result 0
    uint8_t valueForOne = 1;  //!< the octet of the value the output sends for the result 1
};

/// Values of the product defaults
constexpr uint16_t DEFAULT_STARTUP_DELAY_S = 2;
constexpr uint8_t DEFAULT_DEBOUNCE_TIME_MS = 30;
constexpr uint16_t DEFAULT_LONG_KEYPRESS_TIME = 33268; //!< 0.5 s: bit 15 is set, milliseconds in the other bits
constexpr uint16_t MILLISECONDS_FLAG = 0x8000;         //!< bit 15 of a time for the long keypress
constexpr uint8_t DEVICE_TYPE_OTHER = VARIANT_DEVICE_TYPE + 1; //!< another device of the product, not this one

/// The contact change that triggers a function
enum class Trigger : uint8_t
{
    Closing,
    Opening
};

/// What the additional object of a channel sends in relation to the object of the function
enum class AdditionalObject : uint8_t
{
    None,
    SameValue, //!< the value of the object that is switched or toggled (not for toggling on one edge)
    Inverted,  //!< the opposite of that value
    FixedOn,   //!< always ON (toggling on one edge only)
    FixedOff   //!< always OFF (toggling on one edge only)
};

/// What a contact state sends
enum class StateValue : uint8_t
{
    Off,
    On,
    Nothing
};

/// Which contact changes the send delay holds back
enum class StateDelay : uint8_t
{
    None,
    Closing,
    Opening,
    Both
};

/// What happens when the lock object locks a channel that sends the contact state
enum class LockBehaviour : uint8_t
{
    NoAction,          //!< nothing is sent, a cycle goes on
    SendClosed,        //!< the closed state is sent, a cycle goes on
    SendOpen,          //!< the open state is sent, a cycle goes on
    NoActionCycleStops //!< nothing is sent, the cycle stops while the channel is locked
};

/// What an input of the function "Scene" is set to
enum class SceneMode : uint8_t
{
    Recall,          //!< recalls the scene when the contact closes or opens
    RecallBothEdges, //!< recalls the scene with every contact change
    RecallOrSave,    //!< short keypress recalls the scene, long keypress saves it
    SaveBothEdges    //!< "save scene" with both contact changes: not known
};

/// What an input of the function "Dimming" is set to
enum class DimInput : uint8_t
{
    Single,          //!< one input, the direction follows the state
    SingleThreshold, //!< one input, the direction follows the status of the dim value
    PairBrighter,    //!< input of a pair: ON and brighter
    PairDarker       //!< input of a pair: OFF and darker
};

/// The settings of the function "Blinds/Shutter" (octet SUB_TYPE) the ETS product knows
namespace BlindSubType
{
    constexpr uint8_t PAIR_SHORT_STEP_UP = 0;   //!< pair: short = step, long = move; this input moves up
    constexpr uint8_t PAIR_SHORT_STEP_DOWN = 1; //!< pair: short = step, long = move; this input moves down
    constexpr uint8_t PAIR_SHORT_MOVE_UP = 2;   //!< pair: short = move, long = step
    constexpr uint8_t PAIR_SHORT_MOVE_DOWN = 3;
    constexpr uint8_t ALTERNATING_SHORT_STEP = 4; //!< one input that alternates: short = step, long = move
    constexpr uint8_t ALTERNATING_SHORT_MOVE = 6; //!< one input that alternates: short = move, long = step
    constexpr uint8_t PAIR_PRESSED_UP = 8;        //!< pair: pressed = move, released = stop
    constexpr uint8_t PAIR_PRESSED_DOWN = 9;
    constexpr uint8_t PRESSED_UP = 10; //!< one input: pressed = move up, released = stop
    constexpr uint8_t PRESSED_DOWN = 11;
} // namespace BlindSubType

/// Settings of the function "send the contact state"
struct SendStateSetup
{
    StateValue closed = StateValue::On; //!< what the closed contact sends
    StateValue open = StateValue::Off;  //!< what the open contact sends
    StateDelay delay = StateDelay::None;
    uint16_t delaySeconds = 0;
    uint16_t cycleSeconds = 0;      //!< 0: not cyclic
    bool sendClosedAtStart = false; //!< after bus power return with a closed contact
    bool sendOpenAtStart = false;   //!< after bus power return with an open contact
    AdditionalObject additional = AdditionalObject::None;
};

/// The settings of the function "Switch/Send values short/long" (octet SUB_TYPE) of one input
namespace ShortLongSubType
{
    constexpr uint8_t RELEASED = 7; //!< "do not send short button": the short keypress acts when the key is released
    constexpr uint8_t PRESSED = 29; //!< "send short button": the short keypress acts when the key is pressed
    constexpr uint8_t PAIR_RELEASED_FIRST = 23; //!< pair: "do not send short button", first and second input
    constexpr uint8_t PAIR_RELEASED_SECOND = 24;
    constexpr uint8_t PAIR_PRESSED_FIRST = 25; //!< pair: "send short button"
    constexpr uint8_t PAIR_PRESSED_SECOND = 26;
} // namespace ShortLongSubType

/// Codes of the parameters of the function "LED output", from the parameter list of the ETS product
namespace LedCode
{
    constexpr uint8_t ACTIVE_AT_ONE = 0;
    constexpr uint8_t ACTIVE_AT_ZERO = 1;
    constexpr uint8_t BEHAVIOUR_STEADY = 0;
    constexpr uint8_t BEHAVIOUR_BLINKING = 1;
    constexpr uint8_t BEHAVIOUR_PULSE = 2;
    constexpr uint8_t UNDEFINED_OFF = 0;
    constexpr uint8_t UNDEFINED_PULSE = 1;
} // namespace LedCode

/// The settings of the function "LED output": the octets the ETS writes
struct LedSetup
{
    uint8_t activeAt = LedCode::ACTIVE_AT_ONE;
    uint8_t behaviour = LedCode::BEHAVIOUR_STEADY;
    uint8_t undefined = LedCode::UNDEFINED_OFF;
};

/// The codes of the actions of a keypress; the octets at the offsets 20 to 23, 34 and 35 hold them
namespace ActionCode
{
    constexpr uint8_t OFF = 0;
    constexpr uint8_t ON = 1;
    constexpr uint8_t TOGGLE = 2;
    constexpr uint8_t GROUP_FIRST = 4;  //!< the value the first input has sent
    constexpr uint8_t GROUP_SECOND = 5; //!< the value the second input has sent
    constexpr uint8_t NONE = 255;
} // namespace ActionCode

/// An action of a keypress: its code and, if the code is the type of a value, the octets of the field of the value
using ActionSetup = ValueSetup;

/// What an input does with a short and a long keypress
struct ShortLongSetup
{
    uint8_t subType;
    Trigger trigger;
    ActionSetup shortAction;
    ActionSetup longAction;
    uint16_t time; //!< the octets of the time for the long keypress
};

/// What two inputs do with a short and a long keypress, as a pair: the first input is the even channel
struct ShortLongPairSetup
{
    uint8_t firstSubType;
    uint8_t secondSubType;
    Trigger trigger;
    ActionSetup firstShort;
    ActionSetup secondShort;
    ActionSetup firstLong;
    ActionSetup secondLong;
    uint16_t time; //!< the octets of the time for the long keypress
};

/**
 * @brief The octets of the parameter segment, all 0 except the defaults of the general parameters.
 */
class ParameterImage
{
public:
    ParameterImage();

    void setOctet(uint32_t offset, uint8_t value);
    void setWord(uint32_t offset, uint16_t value);
    void setChannelOctet(uint8_t channel, uint32_t offset, uint8_t value);
    void setChannelWord(uint8_t channel, uint32_t offset, uint16_t value);

    /// The channel switches: sends @p value on its object when @p when happens
    void setSwitch(uint8_t channel, Trigger when, bool value, AdditionalObject additional = AdditionalObject::None);

    /// The channel toggles when @p when happens; its additional object sends a fixed value or the opposite one
    void setToggle(uint8_t channel, Trigger when, AdditionalObject additional = AdditionalObject::None);

    /// The channel toggles with every contact change
    void setToggleBothEdges(uint8_t channel, AdditionalObject additional = AdditionalObject::None);

    /// The channel sends the state of its contact
    void setSendState(uint8_t channel, const SendStateSetup& setup);

    /// The channel dims as @p input, with the dim commands darker 1 and brighter 9 and the basic time
    void setDimming(uint8_t channel, DimInput input);

    /// The channel is set to the function "Blinds/Shutter" with the setting @p subType (BlindSubType)
    void setBlinds(uint8_t channel, uint8_t subType);

    /// The channel is set to the function "Scene": scene number @p scene on the bus (0 is scene 1), the contact change
    /// @p when, the time for the long keypress @p time (0: basic setting)
    void setScene(uint8_t channel, SceneMode mode, Trigger when, uint8_t scene, uint16_t time = 0);

    /// The channel sends @p value when @p when happens (the function "Values", "send values" of one input)
    void setValues(uint8_t channel, ValueEdges when, const ValueSetup& value);

    /// The channel with the function "Values" has an additional object that sends @p value; @p time is the octet
    /// pair of the time for the long keypress, 8000h for the additional object
    void setAdditionalValue(uint8_t channel, const ValueSetup& value, uint16_t time);

    /// The two channels are the inputs of a pair that sends @p first and @p second when @p when happens
    void setValuePair(Trigger when, const ValueSetup& first, const ValueSetup& second);

    /// The pair has an additional object that sends @p first for the first and @p second for the second input; @p time
    /// is the octet pair of the time for the long keypress, 8001h or 8000h for the additional object
    void setValuePairAdditional(uint16_t time, const ValueSetup& first, const ValueSetup& second);

    /// The channel is set to the function "Sequence": @p trigger (SequenceTrigger) starts it, @p steps are its steps;
    /// a step that is not active keeps the defaults of the product in the octet of its type
    void setSequence(uint8_t channel, uint8_t trigger, const SequenceSetup& steps);

    /// The channel sends @p closed when its contact is closed and @p open when it is open (the function "Values", "send
    /// values by state"); the delay, the cycle and the action after bus power return are those of @p timing
    void setValuesByState(uint8_t channel, const ValueSetup& closed, const ValueSetup& open,
                          const SendStateSetup& timing);

    /// The channel is set to the function "Switch/Send values short/long" as one input, with @p setup
    void setShortLong(uint8_t channel, const ShortLongSetup& setup);

    /// The two channels are the inputs of a pair of the function "Switch/Send values short/long"
    void setShortLongPair(const ShortLongPairSetup& setup);

    /// The channel is set to the function "LED output" with @p setup; the octets of the other functions have the
    /// defaults of the product
    void setLed(uint8_t channel, const LedSetup& setup);

    /// The logic @p logic (from 0) is set as @p setup
    void setLogic(uint8_t logic, const LogicSetup& setup);

    /// The contact of the input @p input (from 0) of the logic @p logic is set to @p code (LogicSetup has the first
    /// two inputs only)
    void setLogicContact(uint8_t logic, uint8_t input, uint8_t code);

    /// The lock object works on @p channel; switching and toggling ignore @p behaviour
    void setLock(uint8_t channel, LockBehaviour behaviour);

    /// Cuts the segment to @p size octets, as a download of an older or another product would leave it
    void truncate(uint32_t size);

    [[nodiscard]] const std::vector<uint8_t>& octets() const { return content; }

private:
    std::vector<uint8_t> content;
};

#endif /* IN2_TEST_PARAMETER_IMAGE_H_ */
