/*
 *  logic_support.cpp - Helpers of the tests of the logics: image, start, contacts, external objects and the output.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "logic_support.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned START_MARGIN_MS = 2;
    constexpr unsigned DEBOUNCE_MARGIN_MS = 3;
} // namespace

ParameterImage logicImage()
{
    ParameterImage image;
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    image.setOctet(ParameterOffset::DEBOUNCE_TIME, LOGIC_DEBOUNCE_MS);
    return image;
}

std::vector<GroupObjectSetup> logicObjectsOf(const std::vector<uint8_t>& logics)
{
    std::vector<GroupObjectSetup> objects;
    for (const uint8_t logic: logics)
    {
        const std::vector<GroupObjectSetup> own = logicObjects(logic);
        objects.insert(objects.end(), own.begin(), own.end());
    }
    return objects;
}

void startLogicDevice(In2Device& device, const ParameterImage& image, const std::vector<GroupObjectSetup>& objects)
{
    device.download(image, objects);
    device.powerUp();
    device.advance(START_MARGIN_MS);
    device.clearSent();
}

void moveLogicContact(In2Device& device, const uint8_t channel, const bool closed)
{
    device.setContact(channel, closed);
    device.advance(LOGIC_DEBOUNCE_MS + DEBOUNCE_MARGIN_MS);
}

void receiveLogicWrite(In2Device& device, const uint8_t logic, const uint16_t relativeObject, const unsigned value)
{
    device.receiveWrite(objectAddress(logicObject(logic, relativeObject)), value);
    device.advance(1);
}

std::vector<unsigned> outputWrites(const In2Device& device, const uint8_t logic)
{
    return device.written(logicObject(logic, OBJECT_LOGIC_OUTPUT));
}

unsigned readOutput(In2Device& device, const uint8_t logic)
{
    const uint16_t address = objectAddress(logicObject(logic, OBJECT_LOGIC_OUTPUT));
    device.clearSent();
    device.receiveRead(address);
    const std::vector<unsigned> answers = device.sentValues(address, APCI_GROUP_VALUE_RESPONSE_PDU);
    REQUIRE(answers.size() == 1);
    return answers.front();
}
