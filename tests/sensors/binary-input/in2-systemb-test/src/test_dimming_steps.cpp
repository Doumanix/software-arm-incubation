/*
 *  test_dimming_steps.cpp - The function "Dimming", subfunction "dimming with steps", of one input.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned DEBOUNCE_MS = DEFAULT_DEBOUNCE_TIME_MS;
    constexpr unsigned MARGIN_MS = 4;      //!< the application runs in steps of 1 ms
    constexpr unsigned STEP_TIME_MS = 60;  //!< the time for the long keypress and between two steps
    constexpr unsigned SHORT_HOLD_MS = 40; //!< a key that is held less than STEP_TIME_MS
    constexpr unsigned FIRST_STEP_MS = DEBOUNCE_MS + STEP_TIME_MS;  //!< from the closing of the contact
    constexpr unsigned SHORT_SENT_MS = SHORT_HOLD_MS + DEBOUNCE_MS; //!< from the closing of the contact
    constexpr unsigned SETTLE_MS = 300;
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    constexpr unsigned READ_STATUS_AT_START = 0x02; //!< bit 6 of the octet at offset 2004
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;

    constexpr uint8_t MAIN_TYPE_STEPS = 5;
    constexpr uint8_t SUB_TYPE_STEPS = 1;
    constexpr uint8_t SUB_TYPE_SHIFT_SECOND = 0;
    constexpr uint8_t VALUE_TYPE_STEPS = 3;
    constexpr uint8_t TRIGGER_CLOSING_OCTET = 1;
    constexpr uint32_t STEP_OFFSET = 4;
    constexpr uint32_t LOWER_LIMIT_OFFSET = 12;
    constexpr uint32_t UPPER_LIMIT_OFFSET = 16;
    constexpr uint32_t TIME_OFFSET = 30;
    constexpr uint32_t VALUE_TYPE_OFFSET = 20;
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;
    constexpr uint8_t TYPE_ONE_OCTET = 2;
    constexpr uint8_t TYPE_THREE_OCTETS = 6;

    constexpr uint16_t OBJECT_STEPS_STATUS = 3;
    constexpr uint16_t OBJECT_STEPS_VALUE = 4;
    constexpr uint16_t OBJECT_SHIFT_VALUE = 0;
    constexpr uint8_t MAXIMUM = 255;

    /// The limits of most cases
    constexpr uint8_t LOWER = 10;
    constexpr uint8_t UPPER = 200;

    /// What the device sent: when (milliseconds since the timeline began), on which object and the value
    struct Telegram
    {
        unsigned at;
        uint16_t object;
        unsigned value;
    };

    using Telegrams = std::vector<Telegram>;

    /// The device with the time counted in milliseconds and the telegrams it sends noted with their time
    class Timeline
    {
    public:
        explicit Timeline(In2Device& deviceUnderTest) :
            device(deviceUnderTest)
        {}

        [[nodiscard]] unsigned now() const { return elapsed; }

        void advance(const unsigned milliseconds)
        {
            for (unsigned passed = 0; passed < milliseconds; passed++)
            {
                device.advance(1);
                elapsed++;
                note();
            }
        }

        void close(const uint8_t channel) { device.setContact(channel, true); }

        void open(const uint8_t channel) { device.setContact(channel, false); }

        /// The contact is closed for @p heldMs milliseconds, then the debounced opening passes
        void hold(const uint8_t channel, const unsigned heldMs)
        {
            close(channel);
            advance(heldMs);
            open(channel);
            advance(DEBOUNCE_MS + MARGIN_MS);
        }

        /// The telegrams are those of @p expected: the value and the object as given, the time within the margin
        void check(const Telegrams& expected) const
        {
            REQUIRE(telegrams.size() == expected.size());
            for (size_t index = 0; index < expected.size(); index++)
            {
                INFO("telegram " << index);
                CHECK(telegrams[index].object == expected[index].object);
                CHECK(telegrams[index].value == expected[index].value);
                CHECK(telegrams[index].at >= expected[index].at);
                CHECK(telegrams[index].at <= expected[index].at + MARGIN_MS);
            }
        }

    private:
        void note()
        {
            const std::vector<SentTelegram>& sent = device.sentTelegrams();
            for (; seen < sent.size(); seen++)
            {
                for (uint16_t object = 0; object < CHANNELS * OBJECTS_PER_CHANNEL; object++)
                {
                    if (sent[seen].destination == objectAddress(object))
                    {
                        telegrams.push_back({elapsed, object, sent[seen].value});
                    }
                }
            }
        }

        In2Device& device;
        unsigned elapsed = 0;
        size_t seen = 0;
        Telegrams telegrams;
    };

    uint16_t valueObject(const uint8_t channel)
    {
        return channelObject(channel, OBJECT_STEPS_VALUE);
    }

    /// The channel is set to "dimming with steps" as the ETS writes it; the other octets are the defaults of the
    /// product
    void setSteps(ParameterImage& image, const uint8_t channel, const uint8_t step, const uint8_t lower,
                  const uint8_t upper, const uint16_t time = MILLISECONDS_FLAG | STEP_TIME_MS)
    {
        image.setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_STEPS);
        image.setChannelOctet(channel, ChannelOffset::SUB_TYPE, SUB_TYPE_STEPS);
        image.setChannelOctet(channel, STEP_OFFSET, step);
        image.setChannelOctet(channel, VALUE_TYPE_OFFSET, VALUE_TYPE_STEPS);
        image.setChannelOctet(channel, OBJECT_TYPE_OFFSET, TYPE_ONE_OCTET);
        image.setChannelOctet(channel, LOWER_LIMIT_OFFSET, lower);
        image.setChannelOctet(channel, UPPER_LIMIT_OFFSET, upper);
        image.setChannelWord(channel, TIME_OFFSET, time);
    }

    /// The status, the value (of the given object type) and the lock object of @p channel
    std::vector<GroupObjectSetup> stepsObjects(const uint8_t channel, const uint8_t valueType = BYTE_1)
    {
        return {groupObject(channelObject(channel, OBJECT_STEPS_STATUS), FLAGS_WRITE_COMM_TRANS_UPDATE, BYTE_1),
                groupObject(valueObject(channel), FLAGS_COMM_TRANS, valueType),
                groupObject(channelObject(channel, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE)};
    }

    /// The device with the function on channel 0, started
    void startSteps(In2Device& device, const ParameterImage& image, const uint8_t valueType = BYTE_1)
    {
        device.download(image, stepsObjects(0, valueType));
        device.startUp();
    }

    /// The device with the function on channel 0 and the limits LOWER and UPPER, started
    void startSteps(In2Device& device, const uint8_t step)
    {
        ParameterImage image;
        setSteps(image, 0, step, LOWER, UPPER);
        startSteps(device, image);
    }

    void writeStatus(In2Device& device, const uint8_t value, const uint8_t channel = 0)
    {
        device.receiveWriteData(objectAddress(channelObject(channel, OBJECT_STEPS_STATUS)), {value});
    }

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(0, OBJECT_LOCK)), value);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Steps: A short keypress toggles between the limits from each range", "[dimming]")
{
    struct Range
    {
        int status; //!< the status before the keypresses, -1: none, the value starts as the lower limit
        unsigned first;
        unsigned second;
    };
    const Range range = GENERATE(Range{-1, UPPER, LOWER}, Range{100, LOWER, UPPER}, Range{UPPER, LOWER, UPPER});
    In2Device device;
    startSteps(device, 25);
    Timeline timeline(device);
    if (range.status >= 0)
    {
        writeStatus(device, static_cast<uint8_t>(range.status));
    }

    timeline.hold(0, SHORT_HOLD_MS);
    timeline.hold(0, SHORT_HOLD_MS);
    const unsigned second = SHORT_HOLD_MS + DEBOUNCE_MS + MARGIN_MS + SHORT_SENT_MS;
    timeline.check({{SHORT_SENT_MS, valueObject(0), range.first}, {second, valueObject(0), range.second}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: A long keypress steps to the limit, sends it once and ends", "[dimming]")
{
    constexpr uint8_t UNEVEN_STEP = 30;
    ParameterImage image;
    setSteps(image, 0, UNEVEN_STEP, 0, 100);
    In2Device device;
    startSteps(device, image);
    Timeline timeline(device);

    // Up from the lower limit: 30, 60, 90, then the limit once, although the key is held on
    timeline.hold(0, 8 * STEP_TIME_MS);
    const unsigned up = FIRST_STEP_MS;
    const unsigned downStart = timeline.now();
    // Down from the upper limit: 70, 40, 10, then the limit once
    timeline.hold(0, 8 * STEP_TIME_MS);
    timeline.check({{up, valueObject(0), 30},
                    {up + STEP_TIME_MS, valueObject(0), 60},
                    {up + 2 * STEP_TIME_MS, valueObject(0), 90},
                    {up + 3 * STEP_TIME_MS, valueObject(0), 100},
                    {downStart + FIRST_STEP_MS, valueObject(0), 70},
                    {downStart + FIRST_STEP_MS + STEP_TIME_MS, valueObject(0), 40},
                    {downStart + FIRST_STEP_MS + 2 * STEP_TIME_MS, valueObject(0), 10},
                    {downStart + FIRST_STEP_MS + 3 * STEP_TIME_MS, valueObject(0), 0}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: Releasing the key between two steps ends the steps and sends nothing",
                 "[dimming]")
{
    In2Device device;
    startSteps(device, 10);
    Timeline timeline(device);

    // The contact opens 10 ms before the third step, the debounced opening comes 30 ms later
    timeline.hold(0, FIRST_STEP_MS + 2 * STEP_TIME_MS - DEBOUNCE_MS - 10);
    timeline.advance(SETTLE_MS);
    timeline.check(
            {{FIRST_STEP_MS, valueObject(0), LOWER + 10}, {FIRST_STEP_MS + STEP_TIME_MS, valueObject(0), LOWER + 20}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: The direction is the opposite of the last long keypress, a short one keeps it",
                 "[dimming]")
{
    constexpr uint8_t STEP = 10;
    constexpr uint8_t MIDDLE = 50;
    ParameterImage image;
    setSteps(image, 0, STEP, 0, 100);
    In2Device device;
    startSteps(device, image);
    Timeline timeline(device);
    Telegrams expected;

    // Three long keypresses from the middle, each with one step, a short one between them: darker the first time
    // after the start, then brighter, then darker
    const unsigned results[] = {MIDDLE - STEP, MIDDLE + STEP, MIDDLE - STEP};
    for (const unsigned result: results)
    {
        writeStatus(device, MIDDLE);
        unsigned start = timeline.now();
        timeline.hold(0, FIRST_STEP_MS + 10);
        expected.push_back({start + FIRST_STEP_MS, valueObject(0), result});
        start = timeline.now();
        timeline.hold(0, SHORT_HOLD_MS);
        expected.push_back({start + SHORT_SENT_MS, valueObject(0), 0});
    }
    timeline.check(expected);
}

TEST_CASE_METHOD(In2TestFixture, "Steps: The value never leaves the octet", "[dimming]")
{
    struct Run
    {
        uint8_t step;
        unsigned up;   //!< the values of the keypress up from the lower limit 0
        unsigned last; //!< the values of the keypress down from the upper limit
    };
    const Run run = GENERATE(Run{200, 200, 55}, Run{MAXIMUM, MAXIMUM, 0});
    ParameterImage image;
    setSteps(image, 0, run.step, 0, MAXIMUM);
    In2Device device;
    startSteps(device, image);
    Timeline timeline(device);

    timeline.hold(0, 4 * STEP_TIME_MS);
    const unsigned downStart = timeline.now();
    timeline.hold(0, 4 * STEP_TIME_MS);
    Telegrams expected = {{FIRST_STEP_MS, valueObject(0), run.up}};
    if (run.up != MAXIMUM)
    {
        expected.push_back({FIRST_STEP_MS + STEP_TIME_MS, valueObject(0), MAXIMUM});
    }
    expected.push_back({downStart + FIRST_STEP_MS, valueObject(0), run.last});
    if (run.last != 0)
    {
        expected.push_back({downStart + FIRST_STEP_MS + STEP_TIME_MS, valueObject(0), 0});
    }
    timeline.check(expected);
}

TEST_CASE_METHOD(In2TestFixture, "Steps: The status object sets the value at rest, not while the key is held",
                 "[dimming]")
{
    ParameterImage image;
    setSteps(image, 0, 10, 0, 100);
    In2Device device;
    startSteps(device, image);
    Timeline timeline(device);

    writeStatus(device, 50);
    const unsigned start = timeline.now();
    timeline.close(0);
    timeline.advance(FIRST_STEP_MS + 10); // the first step 40 is sent
    writeStatus(device, 90);              // a value of the actuator on the way, it is not taken
    timeline.advance(STEP_TIME_MS - 20);  // the second step 30 is sent, the contact opens before the third
    timeline.open(0);
    timeline.advance(DEBOUNCE_MS + MARGIN_MS + SETTLE_MS);
    writeStatus(device, 90); // at rest the status is taken: brighter this time
    const unsigned again = timeline.now();
    timeline.hold(0, FIRST_STEP_MS + 10);
    timeline.check({{start + FIRST_STEP_MS, valueObject(0), 40},
                    {start + FIRST_STEP_MS + STEP_TIME_MS, valueObject(0), 30},
                    {again + FIRST_STEP_MS, valueObject(0), 100}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: A status outside of the limits comes back with the next step", "[dimming]")
{
    constexpr uint8_t BELOW = 5;
    constexpr uint8_t ABOVE = 250;
    ParameterImage image;
    setSteps(image, 0, 10, 20, 100);
    In2Device device;
    startSteps(device, image);
    Timeline timeline(device);
    Telegrams expected;

    writeStatus(device, BELOW);
    unsigned start = timeline.now();
    timeline.hold(0, SHORT_HOLD_MS);
    expected.push_back({start + SHORT_SENT_MS, valueObject(0), 100});
    writeStatus(device, ABOVE);
    start = timeline.now();
    timeline.hold(0, SHORT_HOLD_MS);
    expected.push_back({start + SHORT_SENT_MS, valueObject(0), 20});
    writeStatus(device, BELOW);
    start = timeline.now();
    timeline.hold(0, FIRST_STEP_MS + 10);
    expected.push_back({start + FIRST_STEP_MS, valueObject(0), 20});
    writeStatus(device, ABOVE);
    start = timeline.now();
    timeline.hold(0, FIRST_STEP_MS + 10);
    expected.push_back({start + FIRST_STEP_MS, valueObject(0), 100});
    timeline.check(expected);
}

TEST_CASE_METHOD(In2TestFixture, "Steps: The status object is requested once at the start if the parameter says so",
                 "[dimming]")
{
    const bool requested = GENERATE(true, false);
    ParameterImage image;
    setSteps(image, 0, 10, 0, 100);
    if (requested)
    {
        image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    }
    In2Device device;
    device.download(image, stepsObjects(0));
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);

    unsigned expected = 0;
    if (requested)
    {
        expected = 1;
    }
    const uint16_t status = objectAddress(channelObject(0, OBJECT_STEPS_STATUS));
    CHECK(device.sentCount(status, APCI_GROUP_VALUE_READ_PDU) == expected);
    CHECK(device.sentCount(objectAddress(channelObject(1, OBJECT_STEPS_STATUS)), APCI_GROUP_VALUE_READ_PDU) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Steps: The time 0 takes the basic setting of the long keypress", "[dimming]")
{
    ParameterImage image;
    setSteps(image, 0, 25, LOWER, UPPER, 0);
    In2Device device;
    startSteps(device, image);
    Timeline timeline(device);
    const unsigned basicMs = DEFAULT_LONG_KEYPRESS_TIME - MILLISECONDS_FLAG;

    timeline.hold(0, basicMs - 100); // short
    const unsigned start = timeline.now();
    timeline.hold(0, basicMs + 100); // long: darker from the upper limit
    timeline.check({{basicMs - 100 + DEBOUNCE_MS, valueObject(0), UPPER},
                    {start + DEBOUNCE_MS + basicMs, valueObject(0), UPPER - 25}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: The lock stops the function, the status is followed while locked", "[dimming]")
{
    In2Device device;
    startSteps(device, 10);
    Timeline timeline(device);

    lock(device, LOCKED);
    timeline.hold(0, SHORT_HOLD_MS);
    timeline.hold(0, 3 * STEP_TIME_MS);
    writeStatus(device, 70);
    lock(device, RELEASED);
    const unsigned start = timeline.now();
    timeline.hold(0, SHORT_HOLD_MS);
    timeline.check({{start + SHORT_SENT_MS, valueObject(0), LOWER}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: A key that is held when the lock begins acts after it is pressed again",
                 "[dimming]")
{
    In2Device device;
    startSteps(device, 10);
    Timeline timeline(device);

    // A short keypress that the lock ends sends nothing
    timeline.close(0);
    timeline.advance(SHORT_HOLD_MS);
    lock(device, LOCKED);
    timeline.open(0);
    timeline.advance(SETTLE_MS);
    lock(device, RELEASED);

    // A key that steps: the lock ends the steps, the key that is held on does not start them again
    const unsigned start = timeline.now();
    timeline.close(0);
    timeline.advance(FIRST_STEP_MS + 10);
    lock(device, LOCKED);
    timeline.advance(3 * STEP_TIME_MS);
    lock(device, RELEASED);
    timeline.advance(3 * STEP_TIME_MS);
    timeline.open(0);
    timeline.advance(SETTLE_MS);
    const unsigned again = timeline.now();
    timeline.hold(0, FIRST_STEP_MS + 10);
    timeline.check(
            {{start + FIRST_STEP_MS, valueObject(0), LOWER + 10}, {again + FIRST_STEP_MS, valueObject(0), LOWER}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: The time that ends with the release counts as a long keypress", "[dimming]")
{
    In2Device device;
    startSteps(device, 10);
    Timeline timeline(device);

    // The debounced opening comes in the loop pass in which the time ends: a step, no toggling
    timeline.hold(0, STEP_TIME_MS);
    timeline.advance(SETTLE_MS);
    timeline.check({{FIRST_STEP_MS, valueObject(0), LOWER + 10}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: A key that is held when the lock ends acts after it is pressed again",
                 "[dimming]")
{
    In2Device device;
    startSteps(device, 10);
    Timeline timeline(device);

    lock(device, LOCKED);
    timeline.close(0);
    timeline.advance(SHORT_HOLD_MS);
    lock(device, RELEASED);
    timeline.advance(3 * STEP_TIME_MS); // no step although the key is held
    timeline.open(0);
    timeline.advance(DEBOUNCE_MS + MARGIN_MS + SETTLE_MS); // and no toggling when it is released
    const unsigned start = timeline.now();
    timeline.hold(0, SHORT_HOLD_MS);
    timeline.check({{start + SHORT_SENT_MS, valueObject(0), UPPER}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: A download while the key is held starts the function again", "[dimming]")
{
    In2Device device;
    startSteps(device, 10);
    device.setContact(0, true);
    device.advance(FIRST_STEP_MS + 10);
    REQUIRE(device.written(valueObject(0)) == std::vector<unsigned>{LOWER + 10});

    device.stopApplication(); // the download, the key is still held
    ParameterImage image;
    setSteps(image, 0, 25, LOWER, UPPER);
    device.download(image, stepsObjects(0));
    device.startUp();
    Timeline timeline(device);
    timeline.advance(SETTLE_MS); // the key that is held at the start does nothing
    timeline.open(0);
    timeline.advance(DEBOUNCE_MS + MARGIN_MS + SETTLE_MS);
    const unsigned start = timeline.now();
    timeline.hold(0, FIRST_STEP_MS + 10);
    timeline.check({{start + FIRST_STEP_MS, valueObject(0), LOWER + 25}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: A setting that is not known stays silent", "[dimming]")
{
    struct Setting
    {
        uint32_t offset;
        uint8_t value;
    };
    const Setting setting =
            GENERATE(Setting{STEP_OFFSET, 0}, Setting{LOWER_LIMIT_OFFSET, UPPER},
                     Setting{LOWER_LIMIT_OFFSET, UPPER + 1}, Setting{OBJECT_TYPE_OFFSET, TYPE_THREE_OCTETS});
    ParameterImage image;
    setSteps(image, 0, 10, LOWER, UPPER);
    image.setChannelOctet(0, setting.offset, setting.value);
    In2Device device;
    startSteps(device, image);

    device.holdKey(0, SHORT_HOLD_MS);
    device.holdKey(0, 4 * STEP_TIME_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Steps: A value goes only on an object of 1 octet", "[dimming]")
{
    ParameterImage image;
    setSteps(image, 0, 10, LOWER, UPPER);
    In2Device device;
    startSteps(device, image, BYTE_2);

    device.holdKey(0, SHORT_HOLD_MS);
    device.holdKey(0, 4 * STEP_TIME_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Steps: The contact change at offset 38 is not read", "[dimming]")
{
    const uint8_t trigger = GENERATE(as<uint8_t>{}, 0, 1, 2, MAXIMUM);
    ParameterImage image;
    setSteps(image, 0, 10, LOWER, UPPER);
    image.setChannelOctet(0, ChannelOffset::TRIGGER, trigger);
    In2Device device;
    startSteps(device, image);
    Timeline timeline(device);

    timeline.hold(0, SHORT_HOLD_MS);
    timeline.check({{SHORT_SENT_MS, valueObject(0), UPPER}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: Two inputs with the setting each have their own value and object", "[dimming]")
{
    ParameterImage image;
    setSteps(image, 0, 10, LOWER, UPPER);
    setSteps(image, 1, 50, LOWER, UPPER);
    In2Device device;
    std::vector<GroupObjectSetup> objects = stepsObjects(0);
    const std::vector<GroupObjectSetup> second = stepsObjects(1);
    objects.insert(objects.end(), second.begin(), second.end());
    device.download(image, objects);
    device.startUp();
    Timeline timeline(device);
    writeStatus(device, UPPER, 1);

    timeline.hold(0, SHORT_HOLD_MS);
    const unsigned secondStart = timeline.now();
    timeline.hold(1, FIRST_STEP_MS + 10);
    const unsigned firstAgain = timeline.now();
    timeline.hold(0, FIRST_STEP_MS + 10);
    timeline.check({{SHORT_SENT_MS, valueObject(0), UPPER},
                    {secondStart + FIRST_STEP_MS, valueObject(1), UPPER - 50},
                    {firstAgain + FIRST_STEP_MS, valueObject(0), UPPER - 10}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: Only the second input has the setting", "[dimming]")
{
    ParameterImage image;
    setSteps(image, 1, 10, LOWER, UPPER);
    In2Device device;
    device.download(image, stepsObjects(1));
    device.startUp();
    Timeline timeline(device);

    timeline.hold(0, SHORT_HOLD_MS);
    timeline.hold(0, FIRST_STEP_MS + 10);
    const unsigned start = timeline.now();
    timeline.hold(1, SHORT_HOLD_MS);
    timeline.check({{start + SHORT_SENT_MS, valueObject(1), UPPER}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: The first input with a partner of another function is no pair", "[dimming]")
{
    ParameterImage image;
    setSteps(image, 0, 10, LOWER, UPPER);
    image.setDimming(1, DimInput::Single);
    In2Device device;
    std::vector<GroupObjectSetup> objects = stepsObjects(0);
    objects.push_back(groupObject(channelObject(1, OBJECT_SWITCH), FLAGS_COMM_TRANS));
    device.download(image, objects);
    device.startUp();
    Timeline timeline(device);

    timeline.hold(0, SHORT_HOLD_MS);
    const unsigned start = timeline.now();
    timeline.hold(1, SHORT_HOLD_MS); // the other channel switches as before
    timeline.check(
            {{SHORT_SENT_MS, valueObject(0), UPPER}, {start + SHORT_SENT_MS, channelObject(1, OBJECT_SWITCH), 1}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: The two inputs of a shift pair stay a pair", "[dimming]")
{
    ParameterImage image;
    setSteps(image, 0, 10, 0, 100);
    setSteps(image, 1, 10, 0, 100);
    image.setChannelOctet(1, ChannelOffset::SUB_TYPE, SUB_TYPE_SHIFT_SECOND);
    image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_CLOSING_OCTET); // the pair has the offset 38
    In2Device device;
    std::vector<GroupObjectSetup> objects = stepsObjects(0);
    const std::vector<GroupObjectSetup> second = stepsObjects(1);
    objects.insert(objects.end(), second.begin(), second.end());
    objects.push_back(groupObject(channelObject(0, OBJECT_SHIFT_VALUE), FLAGS_COMM_TRANS, BYTE_1));
    device.download(image, objects);
    device.startUp();
    Timeline timeline(device);

    // The pair moves one value at the closing of the contact: up with the first input, down with the second one
    timeline.hold(0, SHORT_HOLD_MS);
    const unsigned secondStart = timeline.now();
    timeline.hold(1, SHORT_HOLD_MS);
    timeline.check({{DEBOUNCE_MS, channelObject(0, OBJECT_SHIFT_VALUE), 10},
                    {secondStart + DEBOUNCE_MS, channelObject(0, OBJECT_SHIFT_VALUE), 0}});
}

TEST_CASE_METHOD(In2TestFixture, "Steps: The second input of a shift pair alone stays silent", "[dimming]")
{
    ParameterImage image;
    setSteps(image, 1, 10, LOWER, UPPER);
    image.setChannelOctet(1, ChannelOffset::SUB_TYPE, SUB_TYPE_SHIFT_SECOND);
    In2Device device;
    device.download(image, stepsObjects(1));
    device.startUp();

    device.holdKey(1, SHORT_HOLD_MS);
    device.holdKey(1, 4 * STEP_TIME_MS);
    CHECK(device.sentCount() == 0);
}
