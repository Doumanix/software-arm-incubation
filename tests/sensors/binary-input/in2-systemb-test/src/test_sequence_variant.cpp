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
    recorder.run(5 * 1000);

    // one telegram a second on the objects 0 to 3 of the last channel, nothing on the other channels
    REQUIRE(recorder.telegrams().size() == SEQUENCE_STEPS);
    for (uint8_t step = 0; step < SEQUENCE_STEPS; step++)
    {
        CHECK(recorder.telegrams()[step].object == channelObject(lastChannel, step));
    }
}
