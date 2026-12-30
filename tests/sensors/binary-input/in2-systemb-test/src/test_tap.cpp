/*
 *  test_tap.cpp - The function "Values", subfunction "Tap several times", of one input.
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
    constexpr unsigned MARGIN_MS = 4;     //!< the application runs in steps of 1 ms
    constexpr unsigned TAP_MS = 50;       //!< the time a key is held for a tap, longer than the debounce time
    constexpr unsigned MAX_TIME_MS = 200; //!< the maximum time between two keypresses
    constexpr unsigned LONG_KEYPRESS_MS = 100;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;

    constexpr uint8_t SUB_TYPE_COMMON = 27;
    constexpr uint8_t SUB_TYPE_SEPARATE = 28;
    constexpr uint8_t SUB_TYPE_OTHER = 30; //!< no function uses it
    constexpr uint8_t TRIGGER_OPENING_OCTET = 0;
    constexpr uint8_t TRIGGER_CLOSING_OCTET = 1;
    constexpr uint8_t TRIGGER_NOT_KNOWN = 2;
    constexpr uint32_t TAP_COUNT_OFFSET = 2;
    constexpr uint32_t LONG_VALUE_OFFSET = 16;
    constexpr uint32_t LONG_TYPE_OFFSET = 23;
    constexpr uint32_t LONG_TIME_OFFSET = 30;
    constexpr uint32_t MAX_TIME_OFFSET = 36;
    constexpr uint32_t VALUE_STRIDE = 4;
    constexpr uint8_t TYPE_NONE = 255;
    constexpr uint8_t TYPE_GROUP_CONTROL = 4; //!< what the octet of the long keypress holds for the group control
    constexpr uint8_t LONG_OCTET = 0x77;
    constexpr uint16_t OBJECT_LONG_VALUE = 3;
    constexpr uint8_t FIRST_TYPE_OFFSET = 20;
    constexpr uint8_t TWO_TAPS = 2;
    constexpr uint8_t THREE_TAPS = 3;

    using Octets = std::vector<uint8_t>;
    using Telegrams = std::vector<Octets>;

    /// The value, its type and the object type for a number of keypresses
    struct TapValue
    {
        uint8_t valueType;
        uint8_t objectType;
        Octets octets;
    };

    /// With one object for all values every value is 1 octet; with an object each, every one has a type of its own
    TapValue tapValue(const uint8_t taps, const bool separate)
    {
        if (separate && (taps == TWO_TAPS))
        {
            return {ValueType::TWO_BITS, BIT_2, {0x02}};
        }
        if (separate && (taps == THREE_TAPS))
        {
            return {ValueType::TWO_OCTETS_FLOAT, BYTE_2, {0x30, 0x03}};
        }
        return {ValueType::ONE_OCTET, BYTE_1, {static_cast<uint8_t>(0x10 * taps)}};
    }

    /// The objects: one for all values or one for each, the object of the long keypress and the lock object
    std::vector<GroupObjectSetup> tapObjects(const bool separate)
    {
        std::vector<GroupObjectSetup> objects;
        objects.push_back(groupObject(channelObject(0, 0), FLAGS_COMM_TRANS, BYTE_1));
        if (separate)
        {
            objects.push_back(groupObject(channelObject(0, 1), FLAGS_COMM_TRANS, BIT_2));
            objects.push_back(groupObject(channelObject(0, 2), FLAGS_COMM_TRANS, BYTE_2));
        }
        objects.push_back(groupObject(channelObject(0, OBJECT_LONG_VALUE), FLAGS_COMM_TRANS, BYTE_1));
        objects.push_back(groupObject(channelObject(0, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
        return objects;
    }

    /// What the ETS loads for tapping at most @p maxTaps times (2 or 3)
    ParameterImage tapImage(const bool separate, const uint8_t maxTaps, const Trigger keyIs = Trigger::Closing)
    {
        ParameterImage image;
        image.setWord(ParameterOffset::STARTUP_DELAY, 0);
        image.setChannelOctet(0, ChannelOffset::MAIN_TYPE, 0);
        image.setChannelOctet(0, ChannelOffset::SUB_TYPE, SUB_TYPE_COMMON);
        if (separate)
        {
            image.setChannelOctet(0, ChannelOffset::SUB_TYPE, SUB_TYPE_SEPARATE);
        }
        image.setChannelOctet(0, TAP_COUNT_OFFSET, maxTaps - 1);
        image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_OPENING_OCTET);
        if (keyIs == Trigger::Closing)
        {
            image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_CLOSING_OCTET);
        }
        image.setChannelWord(0, MAX_TIME_OFFSET, MILLISECONDS_FLAG | MAX_TIME_MS);
        if (!separate)
        {
            // The types of the other objects do not count with one object for all values
            image.setChannelOctet(0, FIRST_TYPE_OFFSET + 1, ValueType::TWO_BITS);
            image.setChannelOctet(0, FIRST_TYPE_OFFSET + 2, ValueType::THREE_OCTETS);
        }
        for (uint8_t taps = 1; taps <= maxTaps; taps++)
        {
            const TapValue value = tapValue(taps, separate);
            uint32_t typeOffset = FIRST_TYPE_OFFSET;
            if (separate)
            {
                typeOffset += taps - 1;
            }
            image.setChannelOctet(0, typeOffset, value.valueType);
            for (uint8_t position = 0; position < value.octets.size(); position++)
            {
                image.setChannelOctet(0, ChannelOffset::VALUE + (taps - 1) * VALUE_STRIDE + position,
                                      value.octets[position]);
            }
        }
        return image;
    }

    /// A long keypress sends the value LONG_OCTET on object 3
    void setLong(ParameterImage& image, const uint8_t type = ValueType::ONE_OCTET)
    {
        image.setChannelOctet(0, LONG_TYPE_OFFSET, type);
        image.setChannelOctet(0, LONG_VALUE_OFFSET, LONG_OCTET);
        image.setChannelWord(0, LONG_TIME_OFFSET, MILLISECONDS_FLAG | LONG_KEYPRESS_MS);
    }

    bool restingContact(const Trigger keyIs)
    {
        return keyIs == Trigger::Opening;
    }

    void startTap(In2Device& device, const ParameterImage& image, const bool separate,
                  const Trigger keyIs = Trigger::Closing)
    {
        device.download(image, tapObjects(separate));
        device.setContact(0, restingContact(keyIs));
        device.powerUp();
    }

    void pressKey(In2Device& device, const Trigger keyIs = Trigger::Closing)
    {
        device.setContact(0, !restingContact(keyIs));
    }

    void releaseKey(In2Device& device, const Trigger keyIs = Trigger::Closing)
    {
        device.setContact(0, restingContact(keyIs));
    }

    /// A keypress of @p heldMs between the debounced changes, then @p gapMs until the next keypress could begin
    void tap(In2Device& device, const unsigned gapMs, const unsigned heldMs = TAP_MS,
             const Trigger keyIs = Trigger::Closing)
    {
        pressKey(device, keyIs);
        device.advance(heldMs);
        releaseKey(device, keyIs);
        device.advance(gapMs);
    }

    /// The distance between the debounced contact changes of two keypresses of @p intervalMs
    unsigned gapFor(const unsigned intervalMs)
    {
        return intervalMs - TAP_MS;
    }

    Telegrams values(const In2Device& device, const uint8_t object = 0)
    {
        return device.writtenData(channelObject(0, object));
    }

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(0, OBJECT_LOCK)), value);
    }

    Telegrams expectedFor(const std::vector<uint8_t>& taps, const bool separate)
    {
        Telegrams telegrams;
        for (const uint8_t count: taps)
        {
            telegrams.push_back(tapValue(count, separate).octets);
        }
        return telegrams;
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Tap: The value of the number of keypresses is sent once when the time has passed",
                 "[taps]")
{
    const uint8_t taps = GENERATE(as<uint8_t>{}, 1, 2, 3);
    In2Device device;
    startTap(device, tapImage(false, THREE_TAPS), false);

    for (uint8_t press = 1; press < taps; press++)
    {
        tap(device, gapFor(MAX_TIME_MS / 2));
    }
    tap(device, DEBOUNCE_MS + MARGIN_MS);
    if (taps < THREE_TAPS)
    {
        CHECK(device.sentCount() == 0);
        device.advance(MAX_TIME_MS);
    }
    CHECK(values(device) == expectedFor({taps}, false));
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Tap: With an object for each value the value goes on its own object and type",
                 "[taps]")
{
    const uint8_t taps = GENERATE(as<uint8_t>{}, 1, 2, 3);
    In2Device device;
    startTap(device, tapImage(true, THREE_TAPS), true);

    for (uint8_t press = 1; press < taps; press++)
    {
        tap(device, gapFor(MAX_TIME_MS / 2));
    }
    tap(device, DEBOUNCE_MS + MARGIN_MS);
    device.advance(MAX_TIME_MS);
    for (uint8_t object = 0; object < THREE_TAPS; object++)
    {
        if (object == taps - 1)
        {
            CHECK(values(device, object) == Telegrams{tapValue(taps, true).octets});
        }
        else
        {
            CHECK(values(device, object).empty());
        }
    }
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Tap: The most keypresses are sent at once and more start a new count", "[taps]")
{
    const bool separate = GENERATE(true, false);
    In2Device device;
    startTap(device, tapImage(separate, TWO_TAPS), separate);

    tap(device, gapFor(MAX_TIME_MS / 2));
    tap(device, DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 1); // the second keypress sends at once
    tap(device, DEBOUNCE_MS + MARGIN_MS);
    device.advance(MAX_TIME_MS);
    CHECK(device.sentCount() == 2); // a third keypress is the first of the next count
}

TEST_CASE_METHOD(In2TestFixture, "Tap: The time ends exactly at its limit and begins again with every keypress",
                 "[taps]")
{
    const unsigned intervalMs = GENERATE(as<unsigned>{}, MAX_TIME_MS - 1, MAX_TIME_MS, MAX_TIME_MS + 1);
    In2Device device;
    startTap(device, tapImage(false, THREE_TAPS), false);

    tap(device, gapFor(intervalMs));
    tap(device, DEBOUNCE_MS + MARGIN_MS);
    device.advance(MAX_TIME_MS);
    if (intervalMs < MAX_TIME_MS)
    {
        CHECK(values(device) == expectedFor({2}, false));
    }
    else
    {
        CHECK(values(device) == expectedFor({1, 1}, false));
    }
}

TEST_CASE_METHOD(In2TestFixture, "Tap: Every keypress that is counted begins the time again", "[taps]")
{
    In2Device device;
    startTap(device, tapImage(false, THREE_TAPS), false);

    // Three keypresses 150 ms apart: 300 ms in all, longer than the time of one interval
    tap(device, gapFor(MAX_TIME_MS * 3 / 4));
    tap(device, gapFor(MAX_TIME_MS * 3 / 4));
    CHECK(device.sentCount() == 0);
    tap(device, DEBOUNCE_MS + MARGIN_MS);
    CHECK(values(device) == expectedFor({3}, false));
}

TEST_CASE_METHOD(In2TestFixture, "Tap: The contact change that presses the key is the one of the parameters", "[taps]")
{
    const Trigger keyIs = GENERATE(Trigger::Closing, Trigger::Opening);
    In2Device device;
    startTap(device, tapImage(false, THREE_TAPS, keyIs), false, keyIs);

    tap(device, gapFor(MAX_TIME_MS / 2), TAP_MS, keyIs);
    tap(device, DEBOUNCE_MS + MARGIN_MS, TAP_MS, keyIs);
    device.advance(MAX_TIME_MS);
    CHECK(values(device) == expectedFor({2}, false));
}

TEST_CASE_METHOD(In2TestFixture, "Tap: A long keypress sends its value and drops the keypresses counted before",
                 "[taps]")
{
    ParameterImage image = tapImage(false, THREE_TAPS);
    setLong(image);
    In2Device device;
    startTap(device, image, false);

    tap(device, gapFor(MAX_TIME_MS / 2));
    pressKey(device);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS - MARGIN_MS);
    CHECK(device.sentCount() == 0);
    device.advance(2 * MARGIN_MS);
    CHECK(values(device, OBJECT_LONG_VALUE) == Telegrams{{LONG_OCTET}});
    releaseKey(device);
    device.advance(MAX_TIME_MS + DEBOUNCE_MS);
    CHECK(device.sentCount() == 1); // the release sends nothing and the keypress counted before is dropped
}

TEST_CASE_METHOD(In2TestFixture, "Tap: The time of the long keypress ends exactly at its limit", "[taps]")
{
    const unsigned heldMs = GENERATE(as<unsigned>{}, LONG_KEYPRESS_MS - 1, LONG_KEYPRESS_MS, LONG_KEYPRESS_MS + 1);
    ParameterImage image = tapImage(false, THREE_TAPS);
    setLong(image);
    In2Device device;
    startTap(device, image, false);

    tap(device, DEBOUNCE_MS + MAX_TIME_MS + MARGIN_MS, heldMs);
    if (heldMs < LONG_KEYPRESS_MS)
    {
        CHECK(values(device) == expectedFor({1}, false));
        CHECK(values(device, OBJECT_LONG_VALUE).empty());
    }
    else
    {
        CHECK(values(device).empty());
        CHECK(values(device, OBJECT_LONG_VALUE) == Telegrams{{LONG_OCTET}});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Tap: With the long keypress a keypress counts when the key is released", "[taps]")
{
    ParameterImage image = tapImage(false, TWO_TAPS);
    setLong(image);
    In2Device device;
    startTap(device, image, false);

    pressKey(device);
    device.advance(DEBOUNCE_MS + TAP_MS);
    releaseKey(device);
    device.advance(DEBOUNCE_MS + MAX_TIME_MS - TAP_MS); // the time counts from the release: not over yet
    CHECK(device.sentCount() == 0);
    device.advance(TAP_MS + MARGIN_MS);
    CHECK(values(device) == expectedFor({1}, false));
}

TEST_CASE_METHOD(In2TestFixture, "Tap: A keypress that is held when the time ends is decided when the key is released",
                 "[taps]")
{
    ParameterImage image = tapImage(false, THREE_TAPS);
    setLong(image);
    image.setChannelWord(0, LONG_TIME_OFFSET, MILLISECONDS_FLAG | (4 * MAX_TIME_MS)); // a long keypress is far off
    In2Device device;
    startTap(device, image, false);

    tap(device, DEBOUNCE_MS + MARGIN_MS);
    pressKey(device);
    device.advance(DEBOUNCE_MS + MAX_TIME_MS); // the time of the maximum passes while the key is held
    CHECK(device.sentCount() == 0);
    releaseKey(device);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(values(device) == expectedFor({2}, false)); // this keypress counts as well
}

TEST_CASE_METHOD(In2TestFixture, "Tap: Without a type of a value for the long keypress the key counts at once",
                 "[taps]")
{
    const uint8_t type = GENERATE(as<uint8_t>{}, TYPE_NONE, TYPE_GROUP_CONTROL, 0);
    ParameterImage image = tapImage(false, TWO_TAPS);
    setLong(image, type);
    In2Device device;
    startTap(device, image, false);

    pressKey(device);
    device.advance(DEBOUNCE_MS + 3 * LONG_KEYPRESS_MS); // held long: no long keypress, the key counted when pressed
    releaseKey(device);
    device.advance(DEBOUNCE_MS + MAX_TIME_MS);
    CHECK(values(device) == expectedFor({1}, false));
    CHECK(values(device, OBJECT_LONG_VALUE).empty());
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Tap: A setting that is not known stays silent", "[taps]")
{
    struct Setting
    {
        uint32_t offset;
        uint8_t value;
    };
    const Setting setting = GENERATE(Setting{TAP_COUNT_OFFSET, 0}, Setting{TAP_COUNT_OFFSET, 3},
                                     Setting{ChannelOffset::TRIGGER, TRIGGER_NOT_KNOWN},
                                     Setting{ChannelOffset::SUB_TYPE, SUB_TYPE_OTHER});
    ParameterImage image = tapImage(false, TWO_TAPS);
    image.setChannelOctet(0, setting.offset, setting.value);
    In2Device device;
    startTap(device, image, false);

    tap(device, DEBOUNCE_MS + MARGIN_MS);
    tap(device, DEBOUNCE_MS + MARGIN_MS);
    device.advance(MAX_TIME_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Tap: A number of keypresses without a type of a value sends nothing", "[taps]")
{
    ParameterImage image = tapImage(true, THREE_TAPS);
    image.setChannelOctet(0, FIRST_TYPE_OFFSET + 1, TYPE_NONE);
    In2Device device;
    startTap(device, image, true);

    tap(device, gapFor(MAX_TIME_MS / 2));
    tap(device, DEBOUNCE_MS + MARGIN_MS);
    device.advance(MAX_TIME_MS);
    CHECK(device.sentCount() == 0);
    tap(device, DEBOUNCE_MS + MARGIN_MS + MAX_TIME_MS);
    CHECK(values(device, 0) == Telegrams{tapValue(1, true).octets});
}

TEST_CASE_METHOD(In2TestFixture, "Tap: The lock drops the counted keypresses and nothing is sent while locked",
                 "[taps]")
{
    ParameterImage image = tapImage(false, THREE_TAPS);
    setLong(image);
    In2Device device;
    startTap(device, image, false);

    tap(device, DEBOUNCE_MS + MARGIN_MS);
    lock(device, LOCKED);
    device.advance(MAX_TIME_MS + MARGIN_MS);
    tap(device, DEBOUNCE_MS + MARGIN_MS);
    tap(device, DEBOUNCE_MS + MARGIN_MS, 3 * LONG_KEYPRESS_MS);
    device.advance(MAX_TIME_MS);
    CHECK(device.sentCount() == 0);

    lock(device, RELEASED);
    tap(device, DEBOUNCE_MS + MARGIN_MS + MAX_TIME_MS);
    CHECK(values(device) == expectedFor({1}, false)); // the keypress counted before the lock is gone
}

TEST_CASE_METHOD(In2TestFixture, "Tap: A key that is held when the lock begins acts after it is pressed again",
                 "[taps]")
{
    ParameterImage image = tapImage(false, TWO_TAPS);
    setLong(image);
    In2Device device;
    startTap(device, image, false);

    pressKey(device);
    device.advance(DEBOUNCE_MS + TAP_MS);
    lock(device, LOCKED);
    device.advance(MARGIN_MS);
    lock(device, RELEASED);
    releaseKey(device);
    device.advance(DEBOUNCE_MS + MAX_TIME_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Tap: A key that is held at the start does nothing", "[taps]")
{
    ParameterImage image = tapImage(false, TWO_TAPS);
    In2Device device;
    device.download(image, tapObjects(false));
    device.setContact(0, true);
    device.powerUp();

    device.advance(TAP_MS);
    releaseKey(device);
    device.advance(DEBOUNCE_MS + MAX_TIME_MS);
    CHECK(device.sentCount() == 0);
}
