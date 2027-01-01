/*
 *  counter_support.cpp - Helpers of the tests of the function "Counting": image, objects, impulses and readings.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_support.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr uint8_t MAIN_TYPE_COUNTER = 4;
    constexpr uint8_t SUB_TYPE_COUNTER = 0;
    constexpr uint8_t ACTION_ON_LOCK = 3; //!< what the ETS writes for the action at the lock, the counter ignores it
    constexpr uint8_t CYCLIC_BITS = 0x03; //!< bit 7 (01h) and bit 6 (02h) of the octet at CounterOffset::OPTIONS
    constexpr unsigned WORD_BITS = 16;
    constexpr unsigned IMPULSE_MS = 15; //!< the contact stays closed and open this long, more than the debounce time
    constexpr unsigned STEP_MS = 5;     //!< the application runs in steps of 5 ms, half the debounce time of an input

    /// Flags of a group object that is read, written, sends and is sent (R, W, C, T) with the low priority
    constexpr uint8_t FLAGS_READ_WRITE_COMM_TRANS =
            COMCONF_READ | COMCONF_WRITE | COMCONF_COMM | COMCONF_TRANS | COMCONF_PRIO_LOW;
    /// Flags of a group object that is written and sends (W, C, T) with the low priority
    constexpr uint8_t FLAGS_WRITE_COMM_TRANS = COMCONF_WRITE | COMCONF_COMM | COMCONF_TRANS | COMCONF_PRIO_LOW;

    /// Number of the object @p relativeObject of @p channel
    uint16_t objectOf(const uint8_t channel, const uint16_t relativeObject)
    {
        return channelObject(channel, relativeObject);
    }
} // namespace

void setCounter(ParameterImage& image, const uint8_t channel, const CounterSetup& setup)
{
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    image.setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_COUNTER);
    image.setChannelOctet(channel, ChannelOffset::SUB_TYPE, SUB_TYPE_COUNTER);
    image.setChannelWord(channel, CounterOffset::PULSES, static_cast<uint16_t>(setup.pulses >> WORD_BITS));
    image.setChannelWord(channel, CounterOffset::PULSES + 2, static_cast<uint16_t>(setup.pulses));
    image.setChannelWord(channel, CounterOffset::MULTIPLIER, setup.multiplier);
    image.setChannelWord(channel, CounterOffset::DIVISOR, setup.divisor);
    image.setChannelWord(channel, CounterOffset::SEND_EVERY, setup.sendEvery);
    image.setChannelOctet(channel, CounterOffset::OBJECT_TYPE, setup.type);
    image.setChannelOctet(channel, CounterOffset::COUNT_ON, static_cast<uint8_t>(setup.countOn));
    image.setChannelOctet(channel, CounterOffset::DEBOUNCE_TIME, setup.debounceMs);
    image.setChannelOctet(channel, ChannelOffset::LOCK, ACTION_ON_LOCK);
    if (setup.cycleSeconds != 0)
    {
        image.setChannelOctet(channel, CounterOffset::OPTIONS, CYCLIC_BITS);
        image.setChannelWord(channel, CounterOffset::CYCLE_TIME, setup.cycleSeconds);
    }
}

void setMomentary(ParameterImage& image, const uint8_t channel, const MomentarySetup& setup)
{
    image.setChannelOctet(channel, CounterOffset::MOMENTARY_TYPE, setup.type);
    image.setChannelWord(channel, CounterOffset::MOMENTARY_MULTIPLIER, setup.multiplier);
    image.setChannelWord(channel, CounterOffset::MOMENTARY_DIVISOR, setup.divisor);
    image.setChannelWord(channel, CounterOffset::REFRESH_TIME, setup.refreshSeconds);
    image.setChannelOctet(channel, CounterOffset::CHANGE_PERCENT, setup.changePercent);
}

std::vector<GroupObjectSetup> counterObjects(const uint8_t counterType, const uint8_t momentaryType)
{
    std::vector<GroupObjectSetup> objects;
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        objects.push_back(groupObject(objectOf(channel, OBJECT_COUNTER), FLAGS_READ_WRITE_COMM_TRANS, counterType));
        if (momentaryType != NO_MOMENTARY_OBJECT)
        {
            objects.push_back(groupObject(objectOf(channel, OBJECT_MOMENTARY), FLAGS_READ_COMM_TRANS, momentaryType));
        }
        objects.push_back(groupObject(objectOf(channel, OBJECT_RESET), FLAGS_WRITE_COMM_TRANS));
        objects.push_back(groupObject(objectOf(channel, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
    }
    return objects;
}

void startCounterDevice(In2Device& device, ParameterImage& image, const std::vector<GroupObjectSetup>& objects)
{
    device.download(image, objects);
    device.powerUp();
}

void pulseContact(In2Device& device, const uint8_t channel, const unsigned lastingMs)
{
    device.setContact(channel, true);
    device.advance(lastingMs, STEP_MS);
    device.setContact(channel, false);
    device.advance(lastingMs, STEP_MS);
}

void sendImpulses(In2Device& device, const uint8_t channel, const unsigned count)
{
    for (unsigned impulse = 0; impulse < count; impulse++)
    {
        pulseContact(device, channel, IMPULSE_MS);
    }
}

void writeCounterObject(In2Device& device, const uint8_t channel, const uint16_t relativeObject, const unsigned value)
{
    device.receiveWrite(objectAddress(objectOf(channel, relativeObject)), value);
}

void writeCounterData(In2Device& device, const uint8_t channel, const uint16_t relativeObject,
                      const std::vector<uint8_t>& data)
{
    device.receiveWriteData(objectAddress(objectOf(channel, relativeObject)), data);
}

std::vector<std::vector<uint8_t>> counterWrites(const In2Device& device, const uint8_t channel,
                                                const uint16_t relativeObject)
{
    return device.writtenData(objectOf(channel, relativeObject));
}

std::vector<uint8_t> readCounterObject(In2Device& device, const uint8_t channel, const uint16_t relativeObject)
{
    const uint16_t address = objectAddress(objectOf(channel, relativeObject));
    device.clearSent();
    device.receiveRead(address);
    std::vector<std::vector<uint8_t>> answers;
    for (const SentTelegram& telegram: device.sentTelegrams())
    {
        if ((telegram.destination == address) && (telegram.apci == APCI_GROUP_VALUE_RESPONSE_PDU))
        {
            answers.push_back(telegram.data);
        }
    }
    REQUIRE(answers.size() == 1);
    return answers.front();
}

void downloadCounterOctet(In2Device& device, const uint8_t channel, const uint32_t offset, const uint8_t value)
{
    device.changeParameter(ParameterOffset::CHANNELS + channel * ParameterOffset::CHANNEL_SIZE + offset, value);
    device.stopApplication();
    device.advance(1);
}
