/*
 *  test_sequence.cpp - The function "Sequence" of an input: one keypress sends up to four values one after another.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"
#include "sequence_support.h"
#include "value_cases.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned MS_PER_SECOND = 1000;
    constexpr unsigned DEBOUNCE_MS = 1;
    /// From the contact change to the pass of the application that starts the sequence: one step for the contact to be
    /// seen and one for the debounce time to pass
    constexpr unsigned TRIGGER_MS = 2 * SEQUENCE_STEP_MS;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr unsigned JUMP_MS = 8192; //!< a step of the time that skips the passes of the application in between
    constexpr uint16_t DELAY_BIT_15 = 32768;
    constexpr uint16_t DELAY_MAX = 65535;
    constexpr uint8_t FIRST_CHANNEL = 0;
    constexpr uint8_t OTHER_OCTET = 0x40; //!< a value of the second channel

    using Data = std::vector<uint8_t>;
    using Telegrams = std::vector<SequenceTelegram>;

    // The values of sampleSequence(), the octets as they go on the bus
    const Data FIRST_DATA = {0x0C, 0x1A};
    const Data SECOND_DATA = {0xA5};
    const Data THIRD_DATA = {0x12, 0x34, 0x56};
    const Data FOURTH_DATA = {2};
    const Data STEP_DATA[SEQUENCE_STEPS] = {FIRST_DATA, SECOND_DATA, THIRD_DATA, FOURTH_DATA};

    /// The telegram of step @p step of @p channel that goes out @p atMs after the start
    SequenceTelegram telegram(const unsigned atMs, const uint8_t channel, const uint8_t step)
    {
        return {atMs, channelObject(channel, step), STEP_DATA[step]};
    }

    /// The four telegrams of sampleSequence(1, 1, 1, 1) on @p channel for a contact change @p changeMs after the start
    /// of the recorder: one a second, each the trigger time after the change and the delay later
    Telegrams oneSecondRun(const unsigned changeMs, const uint8_t channel)
    {
        Telegrams run;
        for (uint8_t step = 0; step < SEQUENCE_STEPS; step++)
        {
            run.push_back(telegram(changeMs + TRIGGER_MS + (step + 1) * MS_PER_SECOND, channel, step));
        }
        return run;
    }

    /// Loads @p image and the objects of the steps of @p setup of @p channel and starts the device without a start-up
    /// delay, the contacts are open
    void startSequence(In2Device& device, ParameterImage& image, const uint8_t channel, const SequenceSetup& setup)
    {
        std::vector<GroupObjectSetup> objects;
        addSequenceObjects(objects, channel, setup);
        image.setWord(ParameterOffset::STARTUP_DELAY, 0);
        image.setOctet(ParameterOffset::DEBOUNCE_TIME, DEBOUNCE_MS);
        device.download(image, objects);
        device.powerUp();
    }

    /// The channel runs @p setup when @p trigger says so, the device is started
    void startSequence(In2Device& device, const uint8_t channel, const uint8_t trigger, const SequenceSetup& setup)
    {
        ParameterImage image;
        image.setSequence(channel, trigger, setup);
        startSequence(device, image, channel, setup);
    }

    void lock(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_SEQUENCE_LOCK)), value);
    }

    /// All telegrams the device has sent since the last clearSent()
    size_t sentCount(const In2Device& device)
    {
        return device.sentTelegrams().size();
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Sequence: Four steps go out one by one and each delay counts from the last one",
                 "[sequence]")
{
    In2Device device;
    startSequence(device, FIRST_CHANNEL, SequenceTrigger::CLOSING, sampleSequence(2, 3, 1, 4));

    SequenceRecorder recorder(device);
    device.setContact(FIRST_CHANNEL, true);
    recorder.run(TRIGGER_MS + 11 * MS_PER_SECOND);

    const Telegrams expected = {
            telegram(TRIGGER_MS + 2 * MS_PER_SECOND, FIRST_CHANNEL, 0),
            telegram(TRIGGER_MS + 5 * MS_PER_SECOND, FIRST_CHANNEL, 1),
            telegram(TRIGGER_MS + 6 * MS_PER_SECOND, FIRST_CHANNEL, 2),
            telegram(TRIGGER_MS + 10 * MS_PER_SECOND, FIRST_CHANNEL, 3),
    };
    CHECK(recorder.telegrams() == expected);
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: Every type of value goes on the object of its step", "[sequence]")
{
    const std::vector<ValueCase> cases = valueCases();
    const size_t index = GENERATE_COPY(range(static_cast<size_t>(0), cases.size()));
    const uint8_t step = index % SEQUENCE_STEPS;
    SequenceSetup setup = {inactiveStep(), inactiveStep(), inactiveStep(), inactiveStep()};
    setup[step] = activeStep(cases[index].setup, 0);
    In2Device device;
    startSequence(device, FIRST_CHANNEL, SequenceTrigger::CLOSING, setup);

    SequenceRecorder recorder(device);
    device.setContact(FIRST_CHANNEL, true);
    recorder.run(TRIGGER_MS + 1);

    const Telegrams expected = {{TRIGGER_MS, channelObject(FIRST_CHANNEL, step), cases[index].setup.octets}};
    CHECK(recorder.telegrams() == expected);
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: A step that is not active is skipped with its delay", "[sequence]")
{
    const uint8_t skipped = GENERATE(0, 1, 2, 3);
    const uint16_t leftOverDelay = 7;
    SequenceSetup setup = sampleSequence(1, 1, 1, 1);
    setup[skipped] = inactiveStep(leftOverDelay);
    In2Device device;
    startSequence(device, FIRST_CHANNEL, SequenceTrigger::CLOSING, setup);

    SequenceRecorder recorder(device);
    device.setContact(FIRST_CHANNEL, true);
    recorder.run(TRIGGER_MS + 4 * MS_PER_SECOND);

    Telegrams expected;
    unsigned seconds = 0;
    for (uint8_t step = 0; step < SEQUENCE_STEPS; step++)
    {
        if (step != skipped)
        {
            seconds++;
            expected.push_back(telegram(TRIGGER_MS + seconds * MS_PER_SECOND, FIRST_CHANNEL, step));
        }
    }
    CHECK(recorder.telegrams() == expected);
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: With all delays 0 all steps go out at once in a ring of the step numbers",
                 "[sequence]")
{
    In2Device device;
    startSequence(device, FIRST_CHANNEL, SequenceTrigger::CLOSING, sampleSequence(0, 0, 0, 0));

    SequenceRecorder recorder(device);
    device.setContact(FIRST_CHANNEL, true);
    recorder.run(TRIGGER_MS + 1);

    // The steps are written in the same pass in the order of the objects. The sblib sends the objects that wait in a
    // ring from the object behind the one it looked at last: on the bus the order begins at any step and goes upwards
    const Telegrams& sent = recorder.telegrams();
    REQUIRE(sent.size() == SEQUENCE_STEPS);
    for (uint8_t index = 0; index < SEQUENCE_STEPS; index++)
    {
        const uint8_t step = sent[index].object;
        CHECK(sent[index] == telegram(TRIGGER_MS, FIRST_CHANNEL, step));
        CHECK(step == (sent[0].object + index) % SEQUENCE_STEPS);
    }
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: A delay of 32768 seconds or more is seconds and not milliseconds",
                 "[sequence]")
{
    const SequenceSetup setup = {activeStep({ValueType::TWO_OCTETS_FLOAT, FIRST_DATA}, DELAY_BIT_15),
                                 activeStep({ValueType::ONE_OCTET, SECOND_DATA}, DELAY_MAX), inactiveStep(),
                                 inactiveStep()};
    In2Device device;
    startSequence(device, FIRST_CHANNEL, SequenceTrigger::CLOSING, setup);

    SequenceRecorder recorder(device);
    device.setContact(FIRST_CHANNEL, true);
    recorder.run(TRIGGER_MS);
    const unsigned firstMs = DELAY_BIT_15 * MS_PER_SECOND;
    const unsigned secondMs = DELAY_MAX * MS_PER_SECOND;

    // the time jumps, the application sees only the steps of the jumps
    recorder.run(firstMs - 1, JUMP_MS);
    CHECK(recorder.telegrams().empty());
    recorder.run(1);
    REQUIRE(recorder.telegrams().size() == 1);
    CHECK(recorder.telegrams()[0] == telegram(TRIGGER_MS + firstMs, FIRST_CHANNEL, 0));

    recorder.run(secondMs - 1, JUMP_MS);
    CHECK(recorder.telegrams().size() == 1);
    recorder.run(1);
    REQUIRE(recorder.telegrams().size() == 2);
    CHECK(recorder.telegrams()[1] == telegram(TRIGGER_MS + firstMs + secondMs, FIRST_CHANNEL, 1));
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: The contact change that starts it is closing or opening or both",
                 "[sequence]")
{
    const uint8_t trigger = GENERATE(SequenceTrigger::CLOSING, SequenceTrigger::OPENING, SequenceTrigger::BOTH);
    const SequenceSetup setup = {activeStep({ValueType::ONE_BIT, {1}}, 0), inactiveStep(), inactiveStep(),
                                 inactiveStep()};
    In2Device device;
    startSequence(device, FIRST_CHANNEL, trigger, setup);

    const uint16_t object = channelObject(FIRST_CHANNEL, 0);
    device.moveContact(FIRST_CHANNEL, true);
    size_t expectedAfterClosing = 0;
    if (trigger != SequenceTrigger::OPENING)
    {
        expectedAfterClosing = 1;
    }
    CHECK(device.written(object).size() == expectedAfterClosing);

    device.moveContact(FIRST_CHANNEL, false);
    size_t expectedAfterOpening = 0;
    if (trigger != SequenceTrigger::CLOSING)
    {
        expectedAfterOpening = 1;
    }
    CHECK(device.written(object).size() == expectedAfterClosing + expectedAfterOpening);
    CHECK(sentCount(device) == expectedAfterClosing + expectedAfterOpening);
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: The contact change that starts it while it runs begins it again",
                 "[sequence]")
{
    const uint8_t trigger = GENERATE(SequenceTrigger::CLOSING, SequenceTrigger::BOTH);
    SequenceSetup setup = sampleSequence(1, 2, 1, 0);
    setup[3] = inactiveStep();
    In2Device device;
    startSequence(device, FIRST_CHANNEL, trigger, setup);

    SequenceRecorder recorder(device);
    device.setContact(FIRST_CHANNEL, true);
    recorder.run(500);
    if (trigger == SequenceTrigger::CLOSING)
    {
        // opening does nothing, the next closing begins again
        device.setContact(FIRST_CHANNEL, false);
        recorder.run(1000);
        device.setContact(FIRST_CHANNEL, true);
        recorder.run(6000);
    }
    else
    {
        // opening begins again as well
        recorder.run(1000);
        device.setContact(FIRST_CHANNEL, false);
        recorder.run(6000);
    }

    // the first run sent step 1 at 1 s; the second one starts at 1.5 s, and step 2 of the first run is dropped
    const unsigned restartMs = 1500 + TRIGGER_MS;
    const Telegrams expected = {
            telegram(TRIGGER_MS + 1 * MS_PER_SECOND, FIRST_CHANNEL, 0),
            telegram(restartMs + 1 * MS_PER_SECOND, FIRST_CHANNEL, 0),
            telegram(restartMs + 3 * MS_PER_SECOND, FIRST_CHANNEL, 1),
            telegram(restartMs + 4 * MS_PER_SECOND, FIRST_CHANNEL, 2),
    };
    CHECK(recorder.telegrams() == expected);
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: A restart in the middle of a run ends it", "[sequence]")
{
    In2Device device;
    startSequence(device, FIRST_CHANNEL, SequenceTrigger::CLOSING, sampleSequence(1, 2, 1, 1));
    SequenceRecorder beforeRestart(device);
    device.setContact(FIRST_CHANNEL, true);
    beforeRestart.run(1500);
    REQUIRE(beforeRestart.telegrams().size() == 1);

    device.powerUp(); // the contact stays closed, that is no contact change
    SequenceRecorder afterRestart(device);
    afterRestart.run(10 * MS_PER_SECOND);
    CHECK(afterRestart.telegrams().empty());

    // the function works again with the next contact change
    device.setContact(FIRST_CHANNEL, false);
    afterRestart.run(TRIGGER_MS);
    device.setContact(FIRST_CHANNEL, true);
    afterRestart.run(TRIGGER_MS + 1 * MS_PER_SECOND);
    REQUIRE(afterRestart.telegrams().size() == 1);
    CHECK(afterRestart.telegrams()[0].object == channelObject(FIRST_CHANNEL, 0));
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: A new download in the middle of a run ends it", "[sequence]")
{
    In2Device device;
    startSequence(device, FIRST_CHANNEL, SequenceTrigger::CLOSING, sampleSequence(1, 2, 1, 1));
    SequenceRecorder beforeDownload(device);
    device.setContact(FIRST_CHANNEL, true);
    beforeDownload.run(1500);
    REQUIRE(beforeDownload.telegrams().size() == 1);

    // the download brings other delays, the steps of the old run must not go out with them
    device.stopApplication();
    const SequenceSetup newSetup = sampleSequence(1, 1, 1, 1);
    ParameterImage image;
    image.setSequence(FIRST_CHANNEL, SequenceTrigger::CLOSING, newSetup);
    startSequence(device, image, FIRST_CHANNEL, newSetup);
    SequenceRecorder afterDownload(device);
    afterDownload.run(10 * MS_PER_SECOND);
    CHECK(afterDownload.telegrams().empty());

    device.setContact(FIRST_CHANNEL, false);
    afterDownload.run(TRIGGER_MS);
    device.setContact(FIRST_CHANNEL, true);
    afterDownload.run(TRIGGER_MS + 4 * MS_PER_SECOND);
    CHECK(afterDownload.telegrams() == oneSecondRun(10 * MS_PER_SECOND + TRIGGER_MS, FIRST_CHANNEL));
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: While locked the contact change does nothing and the release sends nothing",
                 "[sequence]")
{
    In2Device device;
    startSequence(device, FIRST_CHANNEL, SequenceTrigger::CLOSING, sampleSequence(1, 1, 1, 1));
    lock(device, FIRST_CHANNEL, LOCKED);

    SequenceRecorder recorder(device);
    device.setContact(FIRST_CHANNEL, true);
    recorder.run(5 * MS_PER_SECOND);
    CHECK(recorder.telegrams().empty());

    lock(device, FIRST_CHANNEL, RELEASED);
    recorder.run(5 * MS_PER_SECOND);
    CHECK(recorder.telegrams().empty());

    // after the release the next contact change starts the sequence
    device.setContact(FIRST_CHANNEL, false);
    recorder.run(TRIGGER_MS);
    device.setContact(FIRST_CHANNEL, true);
    recorder.run(TRIGGER_MS + 4 * MS_PER_SECOND);
    CHECK(recorder.telegrams() == oneSecondRun(10 * MS_PER_SECOND + TRIGGER_MS, FIRST_CHANNEL));
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: A lock in the middle of a run ends it and the release sends nothing",
                 "[sequence]")
{
    In2Device device;
    startSequence(device, FIRST_CHANNEL, SequenceTrigger::CLOSING, sampleSequence(1, 2, 1, 1));

    SequenceRecorder recorder(device);
    device.setContact(FIRST_CHANNEL, true);
    recorder.run(1500);
    lock(device, FIRST_CHANNEL, LOCKED);
    recorder.run(10 * MS_PER_SECOND);
    lock(device, FIRST_CHANNEL, RELEASED);
    recorder.run(10 * MS_PER_SECOND);

    const Telegrams expected = {telegram(TRIGGER_MS + 1 * MS_PER_SECOND, FIRST_CHANNEL, 0)};
    CHECK(recorder.telegrams() == expected);
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: A step whose object has another type sends nothing and its time stays",
                 "[sequence]")
{
    const SequenceSetup setup = sampleSequence(2, 3, 1, 4);
    SequenceSetup objectSetup = setup;
    objectSetup[1] = activeStep({ValueType::ONE_BIT, {1}}, 3); // the object of step 2 is a 1 bit object
    ParameterImage image;
    image.setSequence(FIRST_CHANNEL, SequenceTrigger::CLOSING, setup);
    In2Device device;
    startSequence(device, image, FIRST_CHANNEL, objectSetup);

    SequenceRecorder recorder(device);
    device.setContact(FIRST_CHANNEL, true);
    recorder.run(TRIGGER_MS + 11 * MS_PER_SECOND);

    const Telegrams expected = {
            telegram(TRIGGER_MS + 2 * MS_PER_SECOND, FIRST_CHANNEL, 0),
            telegram(TRIGGER_MS + 6 * MS_PER_SECOND, FIRST_CHANNEL, 2),
            telegram(TRIGGER_MS + 10 * MS_PER_SECOND, FIRST_CHANNEL, 3),
    };
    CHECK(recorder.telegrams() == expected);
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: Without an active step or with an unknown contact change it is silent",
                 "[sequence]")
{
    const uint8_t unknownTrigger = 3;
    const uint8_t anotherTrigger = 255;
    const SequenceSetup noSteps = {inactiveStep(1), inactiveStep(1), inactiveStep(1), inactiveStep(1)};
    const SequenceSetup steps = sampleSequence(0, 1, 0, 1);
    uint8_t trigger = SequenceTrigger::BOTH;
    SequenceSetup setup = noSteps;
    SECTION("no active step")
    {
        trigger = SequenceTrigger::BOTH;
        setup = noSteps;
    }
    SECTION("a contact change that is not known")
    {
        trigger = unknownTrigger;
        setup = steps;
    }
    SECTION("another contact change that is not known")
    {
        trigger = anotherTrigger;
        setup = steps;
    }
    In2Device device;
    startSequence(device, FIRST_CHANNEL, trigger, setup);

    // no telegram at all: no other function of the device takes the settings of the sequence
    SequenceRecorder recorder(device);
    device.setContact(FIRST_CHANNEL, true);
    recorder.run(5 * MS_PER_SECOND);
    device.setContact(FIRST_CHANNEL, false);
    recorder.run(5 * MS_PER_SECOND);
    CHECK(recorder.telegrams().empty());
    CHECK(sentCount(device) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Sequence: Two channels run their own sequences at the same time", "[sequence]")
{
    const uint8_t secondChannel = 1;
    const SequenceSetup firstSetup = sampleSequence(1, 1, 1, 1);
    const SequenceSetup secondSetup = {activeStep({ValueType::ONE_BIT, {1}}, 2), inactiveStep(5),
                                       activeStep({ValueType::ONE_OCTET, {OTHER_OCTET}}, 1), inactiveStep()};
    ParameterImage image;
    image.setSequence(FIRST_CHANNEL, SequenceTrigger::CLOSING, firstSetup);
    image.setSequence(secondChannel, SequenceTrigger::OPENING, secondSetup);
    std::vector<GroupObjectSetup> objects;
    addSequenceObjects(objects, FIRST_CHANNEL, firstSetup);
    addSequenceObjects(objects, secondChannel, secondSetup);
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    image.setOctet(ParameterOffset::DEBOUNCE_TIME, DEBOUNCE_MS);
    In2Device device;
    device.download(image, objects);
    device.powerUp();

    SequenceRecorder recorder(device);
    device.setContact(FIRST_CHANNEL, true);
    device.setContact(secondChannel, true); // closing does not start the second channel
    recorder.run(200);
    device.setContact(secondChannel, false);
    recorder.run(TRIGGER_MS + 5 * MS_PER_SECOND);

    const Telegrams expected = {
            telegram(TRIGGER_MS + 1 * MS_PER_SECOND, FIRST_CHANNEL, 0),
            telegram(TRIGGER_MS + 2 * MS_PER_SECOND, FIRST_CHANNEL, 1),
            {200 + TRIGGER_MS + 2 * MS_PER_SECOND, channelObject(secondChannel, 0), {1}},
            telegram(TRIGGER_MS + 3 * MS_PER_SECOND, FIRST_CHANNEL, 2),
            {200 + TRIGGER_MS + 3 * MS_PER_SECOND, channelObject(secondChannel, 2), {OTHER_OCTET}},
            telegram(TRIGGER_MS + 4 * MS_PER_SECOND, FIRST_CHANNEL, 3),
    };
    CHECK(recorder.telegrams() == expected);
}
