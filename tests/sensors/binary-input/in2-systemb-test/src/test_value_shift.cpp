/*
 *  test_value_shift.cpp - The function "Values", subfunction "Shift value", of two inputs as a pair.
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
    constexpr unsigned MARGIN_MS = 4;          //!< the application runs in steps of 1 ms
    constexpr unsigned SHORT_KEYPRESS_MS = 50; //!< longer than the debounce time
    constexpr unsigned REPEAT_MS = 100;
    constexpr unsigned READ_STATUS_AT_START = 0x02; //!< bit 6 of the octet at offset 2004
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;

    constexpr uint8_t MAIN_TYPE_SHIFT = 5;
    constexpr uint8_t MAIN_TYPE_DIMMING = 1;
    constexpr uint8_t SUB_TYPE_UP = 1;
    constexpr uint8_t SUB_TYPE_DOWN = 0;
    constexpr uint8_t TRIGGER_OPENING_OCTET = 0;
    constexpr uint8_t TRIGGER_CLOSING_OCTET = 1;
    constexpr uint8_t TRIGGER_NOT_KNOWN = 2;
    constexpr uint32_t STEP_OFFSET = 4;
    constexpr uint32_t LOWER_LIMIT_OFFSET = 12;
    constexpr uint32_t UPPER_LIMIT_OFFSET = 16;
    constexpr uint32_t REPEAT_TIME_OFFSET = 30;
    constexpr uint32_t TIMER_OPTIONS_OFFSET = 32;
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;
    constexpr uint8_t TYPE_ONE_OCTET = 2;
    constexpr uint8_t TYPE_THREE_OCTETS = 6;
    constexpr uint8_t TIMER_ON_Msk = 0x02;  //!< the bit 6 of the octet at offset 32
    constexpr uint8_t TIMER_OFF_Msk = 0x01; //!< the bit 7
    constexpr uint16_t OBJECT_SHIFT_STATUS = 3;
    constexpr uint8_t MAXIMUM = 255;

    using Values = std::vector<unsigned>;

    /// The objects of the pair: the value, its status and the lock of the first channel
    std::vector<GroupObjectSetup> shiftObjects(const uint8_t objectType = BYTE_1)
    {
        return {groupObject(channelObject(0, OBJECT_VALUE), FLAGS_COMM_TRANS, objectType),
                groupObject(channelObject(0, OBJECT_SHIFT_STATUS), FLAGS_WRITE_COMM_TRANS_UPDATE, BYTE_1),
                groupObject(channelObject(0, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE)};
    }

    /// What the ETS loads for the pair: the step and the limits are those of the first channel
    ParameterImage shiftPair(const uint8_t step, const uint8_t lower, const uint8_t upper,
                             const Trigger keyIs = Trigger::Closing)
    {
        ParameterImage image;
        image.setWord(ParameterOffset::STARTUP_DELAY, 0);
        image.setChannelOctet(0, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SHIFT);
        image.setChannelOctet(1, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SHIFT);
        image.setChannelOctet(0, ChannelOffset::SUB_TYPE, SUB_TYPE_UP);
        image.setChannelOctet(1, ChannelOffset::SUB_TYPE, SUB_TYPE_DOWN);
        image.setChannelOctet(0, OBJECT_TYPE_OFFSET, TYPE_ONE_OCTET);
        image.setChannelOctet(0, STEP_OFFSET, step);
        image.setChannelOctet(0, LOWER_LIMIT_OFFSET, lower);
        image.setChannelOctet(0, UPPER_LIMIT_OFFSET, upper);
        image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_OPENING_OCTET);
        if (keyIs == Trigger::Closing)
        {
            image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_CLOSING_OCTET);
        }
        return image;
    }

    /// The pair repeats the step every REPEAT_MS while a key is held
    void setRepeat(ParameterImage& image)
    {
        image.setChannelOctet(0, TIMER_OPTIONS_OFFSET, TIMER_ON_Msk | TIMER_OFF_Msk);
        image.setChannelWord(0, REPEAT_TIME_OFFSET, MILLISECONDS_FLAG | REPEAT_MS);
    }

    bool restingContact(const Trigger keyIs)
    {
        return keyIs == Trigger::Opening;
    }

    void startShift(In2Device& device, const ParameterImage& image, const Trigger keyIs = Trigger::Closing,
                    const uint8_t objectType = BYTE_1)
    {
        device.download(image, shiftObjects(objectType));
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            device.setContact(channel, restingContact(keyIs));
        }
        device.powerUp();
    }

    void pressKey(In2Device& device, const uint8_t channel, const Trigger keyIs = Trigger::Closing)
    {
        device.setContact(channel, !restingContact(keyIs));
    }

    void releaseKey(In2Device& device, const uint8_t channel, const Trigger keyIs = Trigger::Closing)
    {
        device.setContact(channel, restingContact(keyIs));
    }

    /// A keypress of @p heldMs between the debounced changes
    void keypress(In2Device& device, const uint8_t channel, const unsigned heldMs = SHORT_KEYPRESS_MS,
                  const Trigger keyIs = Trigger::Closing)
    {
        pressKey(device, channel, keyIs);
        device.advance(heldMs);
        releaseKey(device, channel, keyIs);
        device.advance(DEBOUNCE_MS + MARGIN_MS);
    }

    void up(In2Device& device)
    {
        keypress(device, 0);
    }

    void down(In2Device& device)
    {
        keypress(device, 1);
    }

    Values values(const In2Device& device)
    {
        return device.written(channelObject(0, OBJECT_VALUE));
    }

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(0, OBJECT_LOCK)), value);
    }

    void writeStatus(In2Device& device, const unsigned value)
    {
        device.receiveWriteData(objectAddress(channelObject(0, OBJECT_SHIFT_STATUS)), {static_cast<uint8_t>(value)});
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Shift: The first input shifts up and the second input down, from the lower limit",
                 "[shift]")
{
    const uint8_t lower = GENERATE(as<uint8_t>{}, 0, 20);
    const Trigger keyIs = GENERATE(Trigger::Closing, Trigger::Opening);
    In2Device device;
    startShift(device, shiftPair(10, lower, 100, keyIs), keyIs);

    keypress(device, 0, SHORT_KEYPRESS_MS, keyIs);
    keypress(device, 0, SHORT_KEYPRESS_MS, keyIs);
    keypress(device, 1, SHORT_KEYPRESS_MS, keyIs);
    keypress(device, 1, SHORT_KEYPRESS_MS, keyIs);
    keypress(device, 1, SHORT_KEYPRESS_MS, keyIs);
    CHECK(values(device) == Values{lower + 10u, lower + 20u, lower + 10u, lower, lower});
}

TEST_CASE_METHOD(In2TestFixture, "Shift: A step over a limit stops at the limit, which is sent again at the limit",
                 "[shift]")
{
    In2Device device;
    startShift(device, shiftPair(30, 10, 100));

    for (uint8_t press = 0; press < 5; press++)
    {
        up(device);
    }
    for (uint8_t press = 0; press < 5; press++)
    {
        down(device);
    }
    CHECK(values(device) == Values{40, 70, 100, 100, 100, 70, 40, 10, 10, 10});
}

TEST_CASE_METHOD(In2TestFixture, "Shift: The value never leaves the octet", "[shift]")
{
    struct Run
    {
        uint8_t step;
        unsigned ups; //!< keypresses of the first input, then the second input follows
        Values expected;
    };
    const Run run = GENERATE(Run{MAXIMUM, 1, {MAXIMUM, 0, 0}}, Run{100, 3, {100, 200, MAXIMUM, 155, 55, 0}},
                             Run{200, 2, {200, MAXIMUM, 55, 0}});
    In2Device device;
    startShift(device, shiftPair(run.step, 0, MAXIMUM));

    for (unsigned press = 0; press < run.expected.size(); press++)
    {
        if (press < run.ups)
        {
            up(device);
        }
        else
        {
            down(device);
        }
    }
    CHECK(values(device) == run.expected);
}

TEST_CASE_METHOD(In2TestFixture, "Shift: A key that is held repeats the step until the limit is sent", "[shift]")
{
    ParameterImage image = shiftPair(10, 0, 50);
    setRepeat(image);
    In2Device device;
    startShift(device, image);

    pressKey(device, 0);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(values(device) == Values{10});
    device.advance(REPEAT_MS);
    CHECK(values(device) == Values{10, 20});
    device.advance(10 * REPEAT_MS); // the limit ends the repetition
    CHECK(values(device) == Values{10, 20, 30, 40, 50});
    releaseKey(device, 0);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(values(device) == Values{10, 20, 30, 40, 50});
}

TEST_CASE_METHOD(In2TestFixture, "Shift: The repetition ends when the key is released", "[shift]")
{
    ParameterImage image = shiftPair(10, 0, 100);
    setRepeat(image);
    In2Device device;
    startShift(device, image);

    keypress(device, 0, 2 * REPEAT_MS + MARGIN_MS);
    device.advance(3 * REPEAT_MS);
    CHECK(values(device) == Values{10, 20, 30});
}

TEST_CASE_METHOD(In2TestFixture, "Shift: The step is repeated only if both bits for the timers are set", "[shift]")
{
    const uint8_t options = GENERATE(as<uint8_t>{}, 0, TIMER_ON_Msk, TIMER_OFF_Msk);
    ParameterImage image = shiftPair(10, 0, 100);
    image.setChannelOctet(0, TIMER_OPTIONS_OFFSET, options);
    image.setChannelWord(0, REPEAT_TIME_OFFSET, MILLISECONDS_FLAG | REPEAT_MS);
    In2Device device;
    startShift(device, image);

    keypress(device, 1, 3 * REPEAT_MS);
    keypress(device, 0, 3 * REPEAT_MS);
    CHECK(values(device) == Values{0, 10});
}

TEST_CASE_METHOD(In2TestFixture, "Shift: The repetition of the second input moves down to its limit", "[shift]")
{
    ParameterImage image = shiftPair(25, 0, 100);
    setRepeat(image);
    In2Device device;
    startShift(device, image);

    keypress(device, 0, 3 * REPEAT_MS + MARGIN_MS); // 25, 50, 75, 100
    pressKey(device, 1);
    device.advance(DEBOUNCE_MS + 5 * REPEAT_MS);
    releaseKey(device, 1);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(values(device) == Values{25, 50, 75, 100, 75, 50, 25, 0});
}

TEST_CASE_METHOD(In2TestFixture, "Shift: The status object sets the value, also outside of the limits", "[shift]")
{
    In2Device device;
    startShift(device, shiftPair(10, 20, 100));

    writeStatus(device, 50);
    up(device);
    writeStatus(device, 200);
    up(device);
    writeStatus(device, 200);
    down(device);
    writeStatus(device, 5);
    down(device);
    writeStatus(device, 5);
    up(device);
    CHECK(values(device) == Values{60, 100, 100, 20, 20});
}

TEST_CASE_METHOD(In2TestFixture, "Shift: The status object is requested once at the start if the parameter says so",
                 "[shift]")
{
    const bool requested = GENERATE(true, false);
    ParameterImage image = shiftPair(10, 0, 100);
    if (requested)
    {
        image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    }
    In2Device device;
    device.download(image, shiftObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);

    unsigned expected = 0;
    if (requested)
    {
        expected = 1;
    }
    const uint16_t status = objectAddress(channelObject(0, OBJECT_SHIFT_STATUS));
    CHECK(device.sentCount(status, APCI_GROUP_VALUE_READ_PDU) == expected);
    CHECK(device.sentCount(objectAddress(channelObject(1, OBJECT_SHIFT_STATUS)), APCI_GROUP_VALUE_READ_PDU) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Shift: Both keys at the same time act on the one value", "[shift]")
{
    In2Device device;
    startShift(device, shiftPair(10, 0, 100));

    up(device);
    pressKey(device, 0);
    pressKey(device, 1);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    releaseKey(device, 0);
    releaseKey(device, 1);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    up(device);
    CHECK(values(device).front() == 10);
    CHECK(values(device).back() == 20); // the value went up and down and up again
}

TEST_CASE_METHOD(In2TestFixture, "Shift: A setting that is not known stays silent", "[shift]")
{
    struct Setting
    {
        uint8_t channel;
        uint32_t offset;
        uint8_t value;
    };
    const Setting setting = GENERATE(
            Setting{0, STEP_OFFSET, 0}, Setting{0, LOWER_LIMIT_OFFSET, 101},
            Setting{0, ChannelOffset::TRIGGER, TRIGGER_NOT_KNOWN}, Setting{0, OBJECT_TYPE_OFFSET, TYPE_THREE_OCTETS},
            Setting{1, ChannelOffset::SUB_TYPE, SUB_TYPE_UP}, Setting{0, ChannelOffset::SUB_TYPE, SUB_TYPE_DOWN},
            Setting{1, ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING},
            Setting{0, ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING});
    ParameterImage image = shiftPair(10, 0, 100);
    image.setChannelOctet(setting.channel, setting.offset, setting.value);
    In2Device device;
    startShift(device, image);

    up(device);
    down(device);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Shift: One input alone (dimming in steps) stays silent", "[shift]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image = shiftPair(10, 0, 100);
    image.setChannelOctet(static_cast<uint8_t>(1 - channel), ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING);
    In2Device device;
    startShift(device, image);

    up(device);
    down(device);
    CHECK(values(device).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Shift: A value goes only on an object of 1 octet", "[shift]")
{
    In2Device device;
    startShift(device, shiftPair(10, 0, 100), Trigger::Closing, BYTE_2);

    up(device);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Shift: Nothing is sent while the channel is locked and the repetition ends",
                 "[shift]")
{
    ParameterImage image = shiftPair(10, 0, 100);
    setRepeat(image);
    In2Device device;
    startShift(device, image);

    pressKey(device, 0);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    lock(device, LOCKED);
    device.advance(5 * REPEAT_MS);
    CHECK(values(device) == Values{10}); // the repetition ended with the lock
    releaseKey(device, 0);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    keypress(device, 1);
    writeStatus(device, 70); // the status is taken while locked
    CHECK(values(device) == Values{10});

    lock(device, RELEASED);
    down(device);
    CHECK(values(device) == Values{10, 60});
}

TEST_CASE_METHOD(In2TestFixture, "Shift: A key that is held at the start does nothing", "[shift]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image = shiftPair(10, 0, 100);
    setRepeat(image);
    In2Device device;
    device.download(image, shiftObjects());
    device.setContact(channel, true);
    device.powerUp();

    device.advance(3 * REPEAT_MS);
    releaseKey(device, channel);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}
