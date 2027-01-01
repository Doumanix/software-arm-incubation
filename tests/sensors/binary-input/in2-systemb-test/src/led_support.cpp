/*
 *  led_support.cpp - Helpers of the tests of the function "LED output": image, objects and the state of the pin.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "led_support.h"

std::vector<GroupObjectSetup> ledObjects(const uint8_t channel, const uint8_t type)
{
    return {groupObject(channelObject(channel, OBJECT_SWITCH), FLAGS_WRITE_COMM, type)};
}

ParameterImage ledImage(const uint8_t channel, const LedSetup& setup)
{
    ParameterImage image;
    image.setLed(channel, setup);
    return image;
}

void startLedDevice(In2Device& device, const ParameterImage& image, const std::vector<GroupObjectSetup>& objects)
{
    device.download(image, objects);
    device.powerUp();
}

void receiveLedValue(In2Device& device, const uint8_t channel, const unsigned value)
{
    device.receiveWrite(objectAddress(channelObject(channel, OBJECT_SWITCH)), value);
}

bool ledLit(const In2Device& device, const uint8_t channel)
{
    return device.pinIsOutput(channel) && device.pinHigh(channel);
}

bool ledStays(In2Device& device, const uint8_t channel, const bool lit, const unsigned durationMs)
{
    bool stayed = ledLit(device, channel) == lit;
    for (unsigned passed = 0; passed < durationMs; passed += LED_OBSERVE_STEP_MS)
    {
        device.advance(LED_OBSERVE_STEP_MS, LED_OBSERVE_STEP_MS);
        stayed = stayed && (ledLit(device, channel) == lit);
    }
    return stayed;
}
