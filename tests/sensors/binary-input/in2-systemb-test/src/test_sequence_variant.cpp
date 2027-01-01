/*
 *  test_sequence_variant.cpp - The function "Sequence" on the last input of the devices with four and six inputs.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"
#include "sequence_support.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned MS_PER_SECOND = 1000;
    constexpr unsigned RUN_MS = 5 * MS_PER_SECOND; //!< four steps of one second each, and a little more
    /// From the contact change to the pass of the application that starts the sequence: one step for the contact to be
    /// seen and the debounce time of the image to pass
    constexpr unsigned TRIGGER_MS = SEQUENCE_STEP_MS + DEFAULT_DEBOUNCE_TIME_MS;

    // The values of sampleSequence(), the octets as they go on the bus
    const std::vector<uint8_t> STEP_DATA[SEQUENCE_STEPS] = {{0x0C, 0x1A}, {0xA5}, {0x12, 0x34, 0x56}, {2}};
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Sequence: The last input of the device sends its steps on its own objects",
                 "[sequence]")
{
    const uint8_t lastChannel = CHANNELS - 1;
    const SequenceSetup setup = sampleSequence(1, 1, 1, 1);
    ParameterImage image;
    image.setSequence(lastChannel, SequenceTrigger::CLOSING, setup);
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    std::vector<GroupObjectSetup> objects;
    addSequenceObjects(objects, lastChannel, setup);
    In2Device device;
    device.download(image, objects);
    device.powerUp();

    SequenceRecorder recorder(device);
    device.setContact(lastChannel, true);
    recorder.run(RUN_MS);

    // one telegram a second on the objects 0 to 3 of the last channel, nothing on the other channels
    std::vector<SequenceTelegram> expected;
    for (uint8_t step = 0; step < SEQUENCE_STEPS; step++)
    {
        expected.push_back(
                {TRIGGER_MS + (step + 1) * MS_PER_SECOND, channelObject(lastChannel, step), STEP_DATA[step]});
    }
    CHECK(recorder.telegrams() == expected);
}
