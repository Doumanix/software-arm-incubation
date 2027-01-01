/*
 *  counter_support.h - Helpers of the tests of the function "Counting": image, objects, impulses and readings.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_TEST_COUNTER_SUPPORT_H_
#define IN2_TEST_COUNTER_SUPPORT_H_

#include "in2_device.h"

#include <cstdint>
#include <vector>

/// Objects of a counting channel (numbers relative to its first object); the lock object 5 is as in In2Device
constexpr uint16_t OBJECT_COUNTER = 0;   //!< meter reading, or 1 bit: the pulse or the state of the threshold
constexpr uint16_t OBJECT_MOMENTARY = 1; //!< momentary value
constexpr uint16_t OBJECT_RESET = 2;     //!< 1 resets the counter

/// Offsets inside the parameters of a counting channel, from the parameter list of the ETS product
namespace CounterOffset
{
    constexpr uint32_t PULSES = 4;                //!< 32 bit, impulses per unit
    constexpr uint32_t MULTIPLIER = 8;            //!< 16 bit, multiplier of the meter reading
    constexpr uint32_t DIVISOR = 10;              //!< 16 bit, divisor of the meter reading, the threshold of 1 bit
    constexpr uint32_t MOMENTARY_TYPE = 12;       //!< the type of the momentary value, 0: none
    constexpr uint32_t MOMENTARY_MULTIPLIER = 16; //!< 16 bit
    constexpr uint32_t MOMENTARY_DIVISOR = 18;    //!< 16 bit
    constexpr uint32_t SEND_EVERY = 28;           //!< 16 bit, N
    constexpr uint32_t CYCLE_TIME = 30;           //!< 16 bit, seconds
    constexpr uint32_t OPTIONS = 32;              //!< bit 6 and 7: cyclic sending
    constexpr uint32_t OBJECT_TYPE = 33;          //!< the type of the meter reading
    constexpr uint32_t COUNT_ON = 38;             //!< the contact change that is an impulse
    constexpr uint32_t DEBOUNCE_TIME = 39;        //!< own debounce time, milliseconds
    constexpr uint32_t REFRESH_TIME = 40;         //!< 16 bit, seconds: the momentary value is calculated
    constexpr uint32_t CHANGE_PERCENT = 42;       //!< the momentary value is sent when it changed this much
} // namespace CounterOffset

/// The octets that name the type of the meter reading and of the momentary value
namespace CounterType
{
    constexpr uint8_t ONE_BIT = 0;
    constexpr uint8_t ONE_OCTET = 2;
    constexpr uint8_t TWO_OCTETS_SIGNED = 5;
    constexpr uint8_t TWO_OCTETS_FLOAT = 4; //!< DPT 9
    constexpr uint8_t TWO_OCTETS_UNSIGNED = 14;
    constexpr uint8_t FOUR_OCTETS_SIGNED = 8;
    constexpr uint8_t FOUR_OCTETS_UNSIGNED = 13;
    constexpr uint8_t FOUR_OCTETS_FLOAT = 9; //!< DPT 14
} // namespace CounterType

/// The contact changes that are an impulse (the octet at CounterOffset::COUNT_ON)
enum class CountOn : uint8_t
{
    Opening = 0,
    Closing = 1,
    Both = 2
};

/// What the ETS writes for a counting input that sends a meter reading, or the state of 1 bit
struct CounterSetup
{
    uint8_t type = CounterType::ONE_BIT;
    uint32_t pulses = 1;     //!< impulses per unit
    uint16_t multiplier = 1; //!< multiplier of the meter reading
    uint16_t divisor = 1;    //!< divisor of the meter reading, with 1 bit the threshold
    uint16_t sendEvery = 1;  //!< N
    CountOn countOn = CountOn::Closing;
    uint8_t debounceMs = 10;   //!< own debounce time
    uint16_t cycleSeconds = 0; //!< 0: not cyclic
};

/// What the ETS writes when the counting input also has a momentary value
struct MomentarySetup
{
    uint8_t type = CounterType::FOUR_OCTETS_FLOAT;
    uint16_t multiplier = 1;
    uint16_t divisor = 1;
    uint16_t refreshSeconds = 60; //!< the momentary value is calculated every this many seconds
    uint8_t changePercent = 10;   //!< and sent when it changed this much
};

/// The channel counts as @p setup says, with no start-up delay
void setCounter(ParameterImage& image, uint8_t channel, const CounterSetup& setup);

/// The counting channel has a momentary value as @p setup says
void setMomentary(ParameterImage& image, uint8_t channel, const MomentarySetup& setup);

/// Value of the type of the momentary value: the channels have no object for it
constexpr uint8_t NO_MOMENTARY_OBJECT = 0xFF;

/// The objects of the counting channels: the counter of @p counterType, the momentary value of @p momentaryType (if it
/// is not NO_MOMENTARY_OBJECT), the object to reset and the lock object
std::vector<GroupObjectSetup> counterObjects(uint8_t counterType, uint8_t momentaryType = NO_MOMENTARY_OBJECT);

/// Loads @p image and @p objects, starts the device without a start-up delay and drops the telegrams of the start
void startCounterDevice(In2Device& device, ParameterImage& image, const std::vector<GroupObjectSetup>& objects);

/// The contact of @p channel closes and opens again, each change lasts @p lastingMs milliseconds
void pulseContact(In2Device& device, uint8_t channel, unsigned lastingMs);

/// The contact of @p channel closes and opens @p count times, with an own debounce time of 10 ms
void sendImpulses(In2Device& device, uint8_t channel, unsigned count);

/// The object @p relativeObject of @p channel receives a write telegram with @p value
void writeCounterObject(In2Device& device, uint8_t channel, uint16_t relativeObject, unsigned value);

/// The object @p relativeObject of @p channel receives a write telegram with the data octets @p data
void writeCounterData(In2Device& device, uint8_t channel, uint16_t relativeObject, const std::vector<uint8_t>& data);

/// The data octets of the write telegrams the object @p relativeObject of @p channel has sent
std::vector<std::vector<uint8_t>> counterWrites(const In2Device& device, uint8_t channel, uint16_t relativeObject);

/// A partial download: the octet at @p offset of the parameters of @p channel changes to @p value, the application does
/// not run while the download goes on, and reads the parameters again afterwards (without a restart)
void downloadCounterOctet(In2Device& device, uint8_t channel, uint32_t offset, uint8_t value);

/// Reads the object @p relativeObject of @p channel from the bus: the data octets of the response; the telegrams sent
/// so far are dropped
std::vector<uint8_t> readCounterObject(In2Device& device, uint8_t channel, uint16_t relativeObject);

#endif /* IN2_TEST_COUNTER_SUPPORT_H_ */
