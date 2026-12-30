/*
 *  test_value_toggle.cpp - The function "Values", subfunction "Toggle values", of one input.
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
    constexpr unsigned MARGIN_MS = 4; //!< the application runs in steps of 1 ms
    constexpr unsigned LONG_KEYPRESS_MS = 100;
    constexpr unsigned SHORT_KEYPRESS_MS = 50;      //!< longer than the debounce time
    constexpr unsigned READ_STATUS_AT_START = 0x02; //!< bit 6 of the octet at offset 2004
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    constexpr unsigned SAVE_SCENE_Msk = 0x80;

    constexpr uint8_t SUB_TYPE_SHORT = 1;
    constexpr uint8_t SUB_TYPE_SHORT_OR_LONG = 3;
    constexpr uint8_t SUB_TYPE_OTHER = 2;
    constexpr uint8_t TRIGGER_OPENING_OCTET = 0;
    constexpr uint8_t TRIGGER_CLOSING_OCTET = 1;
    constexpr uint8_t TRIGGER_NOT_KNOWN = 2;
    constexpr uint32_t SWITCH_MODE_OFFSET = 45;
    constexpr uint8_t OVERRUN_Msk = 0x80;
    constexpr uint32_t COUNT_OFFSET = 2;
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;
    constexpr uint32_t LONG_ACTION_OFFSET = 23;
    constexpr uint32_t LONG_TIME_OFFSET = 36;
    constexpr uint32_t VALUE_STRIDE = 4;

    // The octet at OBJECT_TYPE_OFFSET
    constexpr uint8_t TWO_BITS = 1;
    constexpr uint8_t ONE_OCTET = 2;
    constexpr uint8_t FLOAT = 4;
    constexpr uint8_t UNSIGNED = 5;
    constexpr uint8_t THREE_OCTETS = 6;
    constexpr uint8_t SCENE = 10;

    // The octet at LONG_ACTION_OFFSET
    constexpr uint8_t ACTION_ZERO = 0;
    constexpr uint8_t ACTION_VALUE_1 = 4;
    constexpr uint8_t ACTION_VALUE_4 = 7;
    constexpr uint8_t ACTION_LAST_OR_FIRST = 13;
    constexpr uint8_t ACTION_OFF = 24;
    constexpr uint8_t ACTION_ON = 25;
    constexpr uint8_t ACTION_SAVE_SCENE = 26;
    constexpr uint8_t ACTION_NOT_KNOWN = 9;

    using Telegrams = std::vector<std::vector<uint8_t>>;
    using Octets = std::vector<uint8_t>;
    using Values = std::vector<unsigned>;

    /// A type of the list, the type of its objects and the values it has as they go on the bus
    struct ToggleType
    {
        uint8_t octet;      //!< the octet at OBJECT_TYPE_OFFSET
        uint8_t objectType; //!< BIT_* and BYTE_* of the sblib
        uint8_t octets;     //!< the octets of a value
    };

    const std::vector<ToggleType> TYPES = {{TWO_BITS, BIT_2, 1}, {ONE_OCTET, BYTE_1, 1}, {SCENE, BYTE_1, 1},
                                           {FLOAT, BYTE_2, 2},   {UNSIGNED, BYTE_2, 2},  {THREE_OCTETS, BYTE_3, 3}};

    /// The value @p index of a list: it differs from every other one in every octet
    Octets valueOf(const ToggleType& type, const uint8_t index)
    {
        Octets octets;
        for (uint8_t position = 0; position < type.octets; position++)
        {
            octets.push_back(static_cast<uint8_t>(0x10 * (position + 1) + index));
        }
        if (type.octet == TWO_BITS)
        {
            octets = {index};
        }
        return octets;
    }

    /// The objects of both channels: the value, its status, the additional object and the lock
    std::vector<GroupObjectSetup> toggleObjects(const uint8_t objectType)
    {
        std::vector<GroupObjectSetup> objects;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            objects.push_back(groupObject(channelObject(channel, OBJECT_VALUE), FLAGS_COMM_TRANS, objectType));
            objects.push_back(
                    groupObject(channelObject(channel, OBJECT_STATUS), FLAGS_WRITE_COMM_TRANS_UPDATE, objectType));
            objects.push_back(groupObject(channelObject(channel, OBJECT_ADDITIONAL), FLAGS_COMM_TRANS));
            objects.push_back(groupObject(channelObject(channel, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
        }
        return objects;
    }

    /// What the ETS loads for a list of @p count values (2 to 4) of @p type in @p channel
    void setToggle(ParameterImage& image, const uint8_t channel, const ToggleType& type, const uint8_t count,
                   const Trigger keyIs, const bool overrun = true)
    {
        image.setChannelOctet(channel, ChannelOffset::MAIN_TYPE, 0);
        image.setChannelOctet(channel, ChannelOffset::SUB_TYPE, SUB_TYPE_SHORT);
        image.setChannelOctet(channel, COUNT_OFFSET, count - 1);
        image.setChannelOctet(channel, OBJECT_TYPE_OFFSET, type.octet);
        image.setChannelOctet(channel, ChannelOffset::TRIGGER, TRIGGER_OPENING_OCTET);
        if (keyIs == Trigger::Closing)
        {
            image.setChannelOctet(channel, ChannelOffset::TRIGGER, TRIGGER_CLOSING_OCTET);
        }
        image.setChannelOctet(channel, SWITCH_MODE_OFFSET, 0);
        if (overrun)
        {
            image.setChannelOctet(channel, SWITCH_MODE_OFFSET, OVERRUN_Msk);
        }
        for (uint8_t index = 0; index < count; index++)
        {
            const Octets value = valueOf(type, index);
            for (uint8_t position = 0; position < value.size(); position++)
            {
                image.setChannelOctet(channel, ChannelOffset::VALUE + index * VALUE_STRIDE + position, value[position]);
            }
        }
    }

    /// As setToggle(), with the long keypress and its action
    void setToggleLong(ParameterImage& image, const uint8_t channel, const ToggleType& type, const uint8_t count,
                       const uint8_t action, const Trigger keyIs = Trigger::Closing)
    {
        setToggle(image, channel, type, count, keyIs);
        image.setChannelOctet(channel, ChannelOffset::SUB_TYPE, SUB_TYPE_SHORT_OR_LONG);
        image.setChannelOctet(channel, LONG_ACTION_OFFSET, action);
        image.setChannelWord(channel, LONG_TIME_OFFSET, MILLISECONDS_FLAG | LONG_KEYPRESS_MS);
    }

    bool restingContact(const Trigger keyIs)
    {
        return keyIs == Trigger::Opening;
    }

    /// Loads @p image, the key of @p channel is released and the application starts without a start-up delay
    void startToggle(In2Device& device, ParameterImage& image, const uint8_t objectType, const uint8_t channel = 0,
                     const Trigger keyIs = Trigger::Closing)
    {
        image.setWord(ParameterOffset::STARTUP_DELAY, 0);
        device.download(image, toggleObjects(objectType));
        device.setContact(channel, restingContact(keyIs));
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
    void keypress(In2Device& device, const uint8_t channel, const unsigned heldMs,
                  const Trigger keyIs = Trigger::Closing)
    {
        pressKey(device, channel, keyIs);
        device.advance(heldMs);
        releaseKey(device, channel, keyIs);
        device.advance(DEBOUNCE_MS + MARGIN_MS);
    }

    Telegrams values(const In2Device& device, const uint8_t channel = 0)
    {
        return device.writtenData(channelObject(channel, OBJECT_VALUE));
    }

    void lock(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_LOCK)), value);
    }

    void writeStatus(In2Device& device, const uint8_t channel, const Octets& value)
    {
        device.receiveWriteData(objectAddress(channelObject(channel, OBJECT_STATUS)), value);
    }

    /// The values 0 to @p count - 1 and then the ones in @p more
    Telegrams listOf(const ToggleType& type, const std::vector<uint8_t>& indices)
    {
        Telegrams telegrams;
        for (const uint8_t index: indices)
        {
            telegrams.push_back(valueOf(type, index));
        }
        return telegrams;
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture,
                 "Toggle values: Every type sends its values one after the other and starts with the first",
                 "[toggle-values]")
{
    const ToggleType type = GENERATE(from_range(TYPES));
    const uint8_t count = GENERATE(as<uint8_t>{}, 2, 3, 4);
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    setToggle(image, channel, type, count, Trigger::Closing);
    In2Device device;
    startToggle(device, image, type.objectType, channel);

    std::vector<uint8_t> expected;
    for (uint8_t press = 0; press < count + 1; press++)
    {
        device.moveContact(channel, true);
        device.moveContact(channel, false);
        expected.push_back(press % count);
    }
    CHECK(values(device, channel) == listOf(type, expected));
    CHECK(device.sentCount() == static_cast<size_t>(count + 1));
}

TEST_CASE_METHOD(In2TestFixture,
                 "Toggle values: After the last value comes the first (overrun) or the last again (limit stop)",
                 "[toggle-values]")
{
    const bool overrun = GENERATE(true, false);
    ParameterImage image;
    setToggle(image, 0, TYPES[1], 3, Trigger::Closing, overrun);
    In2Device device;
    startToggle(device, image, BYTE_1);

    for (uint8_t press = 0; press < 5; press++)
    {
        device.moveContact(0, true);
        device.moveContact(0, false);
    }
    if (overrun)
    {
        CHECK(values(device) == listOf(TYPES[1], {0, 1, 2, 0, 1}));
    }
    else
    {
        CHECK(values(device) == listOf(TYPES[1], {0, 1, 2, 2, 2}));
    }
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: Without the long keypress the key acts when the contact changes",
                 "[toggle-values]")
{
    const Trigger keyIs = GENERATE(Trigger::Closing, Trigger::Opening);
    ParameterImage image;
    setToggle(image, 1, TYPES[1], 2, keyIs);
    In2Device device;
    startToggle(device, image, BYTE_1, 1, keyIs);

    pressKey(device, 1, keyIs);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(values(device, 1) == listOf(TYPES[1], {0}));
    releaseKey(device, 1, keyIs);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: With the long keypress a short keypress acts when the key is released",
                 "[toggle-values]")
{
    const Trigger keyIs = GENERATE(Trigger::Closing, Trigger::Opening);
    ParameterImage image;
    setToggleLong(image, 0, TYPES[1], 3, ACTION_VALUE_1, keyIs);
    In2Device device;
    startToggle(device, image, BYTE_1, 0, keyIs);

    pressKey(device, 0, keyIs);
    device.advance(DEBOUNCE_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);
    releaseKey(device, 0, keyIs);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(values(device) == listOf(TYPES[1], {0}));
}

TEST_CASE_METHOD(In2TestFixture,
                 "Toggle values: The long keypress acts when its time has passed and the release sends nothing",
                 "[toggle-values]")
{
    const unsigned heldMs = GENERATE(as<unsigned>{}, LONG_KEYPRESS_MS - 1, LONG_KEYPRESS_MS, LONG_KEYPRESS_MS + 1);
    ParameterImage image;
    setToggleLong(image, 0, TYPES[1], 3, ACTION_VALUE_1 + 2);
    In2Device device;
    startToggle(device, image, BYTE_1);

    keypress(device, 0, heldMs);
    if (heldMs < LONG_KEYPRESS_MS)
    {
        CHECK(values(device) == listOf(TYPES[1], {0}));
    }
    else
    {
        CHECK(values(device) == listOf(TYPES[1], {2}));
    }
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: A long keypress sends the value it names and sets the place",
                 "[toggle-values]")
{
    const uint8_t action = GENERATE(as<uint8_t>{}, 4, 5, 6, 7);
    ParameterImage image;
    setToggleLong(image, 0, TYPES[3], 4, action);
    In2Device device;
    startToggle(device, image, BYTE_2);

    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS);
    keypress(device, 0, SHORT_KEYPRESS_MS);
    const uint8_t named = action - ACTION_VALUE_1;
    CHECK(values(device) == listOf(TYPES[3], {named, static_cast<uint8_t>((named + 1) % 4)}));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: A long keypress names a value only as far as the list has it",
                 "[toggle-values]")
{
    const uint8_t action = GENERATE(as<uint8_t>{}, 6, 7);
    ParameterImage image;
    setToggleLong(image, 0, TYPES[1], 2, action);
    In2Device device;
    startToggle(device, image, BYTE_1);

    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture,
                 "Toggle values: The long keypress sends the last value if the first was sent, else the first",
                 "[toggle-values]")
{
    ParameterImage image;
    setToggleLong(image, 0, TYPES[1], 3, ACTION_LAST_OR_FIRST);
    In2Device device;
    startToggle(device, image, BYTE_1);

    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS); // the place is not known: the first
    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS); // the first was sent: the last
    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS); // the last was sent: the first
    CHECK(values(device) == listOf(TYPES[1], {0, 2, 0}));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: The long keypress sends the value 0 of the type and leaves the place",
                 "[toggle-values]")
{
    const ToggleType type = GENERATE(from_range(TYPES));
    ParameterImage image;
    setToggleLong(image, 0, type, 3, ACTION_ZERO);
    In2Device device;
    startToggle(device, image, type.objectType);

    keypress(device, 0, SHORT_KEYPRESS_MS);
    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS);
    keypress(device, 0, SHORT_KEYPRESS_MS);
    Octets zero(type.octets, 0);
    CHECK(values(device) == Telegrams{valueOf(type, 0), zero, valueOf(type, 1)});
}

TEST_CASE_METHOD(In2TestFixture,
                 "Toggle values: The long keypress sends OFF or ON on the additional object and leaves the place",
                 "[toggle-values]")
{
    const uint8_t action = GENERATE(as<uint8_t>{}, ACTION_OFF, ACTION_ON);
    ParameterImage image;
    setToggleLong(image, 0, TYPES[1], 3, action);
    In2Device device;
    startToggle(device, image, BYTE_1);

    keypress(device, 0, SHORT_KEYPRESS_MS);
    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS);
    keypress(device, 0, SHORT_KEYPRESS_MS);
    CHECK(device.written(channelObject(0, OBJECT_ADDITIONAL)) == Values{static_cast<unsigned>(action == ACTION_ON)});
    CHECK(values(device) == listOf(TYPES[1], {0, 1}));
}

TEST_CASE_METHOD(In2TestFixture,
                 "Toggle values: Saving a scene sends the last scene with the bit 80h and leaves the place",
                 "[toggle-values]")
{
    ParameterImage image;
    setToggleLong(image, 0, TYPES[2], 3, ACTION_SAVE_SCENE);
    In2Device device;
    startToggle(device, image, BYTE_1);

    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS); // no scene was sent yet
    CHECK(device.sentCount() == 0);
    keypress(device, 0, SHORT_KEYPRESS_MS);
    keypress(device, 0, SHORT_KEYPRESS_MS);
    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS);
    keypress(device, 0, SHORT_KEYPRESS_MS);
    const Octets saved = {static_cast<uint8_t>(valueOf(TYPES[2], 1)[0] | SAVE_SCENE_Msk)};
    CHECK(values(device) == Telegrams{valueOf(TYPES[2], 0), valueOf(TYPES[2], 1), saved, valueOf(TYPES[2], 2)});
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: An action of the long keypress that is not known sends nothing",
                 "[toggle-values]")
{
    const uint8_t action = GENERATE(as<uint8_t>{}, ACTION_NOT_KNOWN, ACTION_SAVE_SCENE);
    ParameterImage image;
    setToggleLong(image, 0, TYPES[1], 3, action); // saving belongs to scenes only
    In2Device device;
    startToggle(device, image, BYTE_1);

    keypress(device, 0, SHORT_KEYPRESS_MS);
    device.clearSent();
    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: The status object sets the place to the first value that equals it",
                 "[toggle-values]")
{
    const ToggleType type = GENERATE(TYPES[1], TYPES[3], TYPES[4]);
    ParameterImage image;
    setToggle(image, 0, type, 4, Trigger::Closing);
    In2Device device;
    startToggle(device, image, type.objectType);

    writeStatus(device, 0, valueOf(type, 1));
    device.moveContact(0, true);
    device.moveContact(0, false);
    CHECK(values(device) == listOf(type, {2}));
    writeStatus(device, 0, valueOf(type, 3));
    device.moveContact(0, true);
    CHECK(values(device) == listOf(type, {2, 0}));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: A status that equals no value makes the place unknown",
                 "[toggle-values]")
{
    ParameterImage image;
    setToggle(image, 0, TYPES[1], 3, Trigger::Closing);
    In2Device device;
    startToggle(device, image, BYTE_1);

    device.moveContact(0, true);
    device.moveContact(0, false);
    writeStatus(device, 0, {0xEE});
    device.moveContact(0, true);
    CHECK(values(device) == listOf(TYPES[1], {0, 0}));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: A value that is in the list twice sets the place to the first one",
                 "[toggle-values]")
{
    ParameterImage image;
    setToggle(image, 0, TYPES[1], 3, Trigger::Closing);
    image.setChannelOctet(0, ChannelOffset::VALUE + 2 * VALUE_STRIDE, valueOf(TYPES[1], 0)[0]); // the third = the first
    In2Device device;
    startToggle(device, image, BYTE_1);

    writeStatus(device, 0, valueOf(TYPES[1], 0));
    device.moveContact(0, true);
    CHECK(values(device) == listOf(TYPES[1], {1})); // after the first one, not after the third one
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: The status object is requested at the start if the parameter says so",
                 "[toggle-values]")
{
    const bool requested = GENERATE(true, false);
    ParameterImage image;
    if (requested)
    {
        image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    }
    setToggle(image, 0, TYPES[1], 3, Trigger::Closing);
    In2Device device;
    device.download(image, toggleObjects(BYTE_1));
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);

    unsigned expected = 0;
    if (requested)
    {
        expected = 1;
    }
    CHECK(device.sentCount(objectAddress(channelObject(0, OBJECT_STATUS)), APCI_GROUP_VALUE_READ_PDU) == expected);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: A type without a status object does not request it", "[toggle-values]")
{
    const ToggleType type = GENERATE(TYPES[0], TYPES[2], TYPES[5]);
    ParameterImage image;
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    setToggle(image, 0, type, 2, Trigger::Closing);
    In2Device device;
    device.download(image, toggleObjects(type.objectType));
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);

    CHECK(device.sentCount(objectAddress(channelObject(0, OBJECT_STATUS)), APCI_GROUP_VALUE_READ_PDU) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: A list of a number or a type that is not known stays silent",
                 "[toggle-values]")
{
    struct Setting
    {
        uint32_t offset;
        uint8_t value;
    };
    const Setting setting = GENERATE(Setting{COUNT_OFFSET, 0}, Setting{COUNT_OFFSET, 4}, Setting{OBJECT_TYPE_OFFSET, 0},
                                     Setting{OBJECT_TYPE_OFFSET, 3}, Setting{OBJECT_TYPE_OFFSET, 14},
                                     Setting{ChannelOffset::TRIGGER, TRIGGER_NOT_KNOWN},
                                     Setting{ChannelOffset::SUB_TYPE, SUB_TYPE_OTHER});
    ParameterImage image;
    setToggle(image, 0, TYPES[1], 3, Trigger::Closing);
    image.setChannelOctet(0, setting.offset, setting.value);
    In2Device device;
    startToggle(device, image, BYTE_1);

    device.moveContact(0, true);
    device.moveContact(0, false);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: A value goes only on an object of the type of the list",
                 "[toggle-values]")
{
    ParameterImage image;
    setToggle(image, 0, TYPES[3], 2, Trigger::Closing);
    In2Device device;
    startToggle(device, image, BYTE_1); // the object has 1 octet, the list 2 octets

    device.moveContact(0, true);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture,
                 "Toggle values: Nothing is sent while locked and a held key acts after it is pressed again",
                 "[toggle-values]")
{
    ParameterImage image;
    setToggleLong(image, 0, TYPES[1], 3, ACTION_VALUE_1);
    In2Device device;
    startToggle(device, image, BYTE_1);

    lock(device, 0, LOCKED);
    keypress(device, 0, SHORT_KEYPRESS_MS);
    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
    lock(device, 0, RELEASED);

    pressKey(device, 0); // the lock begins while the key is held: it counts as released
    device.advance(DEBOUNCE_MS + SHORT_KEYPRESS_MS);
    lock(device, 0, LOCKED);
    device.advance(LONG_KEYPRESS_MS + MARGIN_MS);
    lock(device, 0, RELEASED);
    releaseKey(device, 0);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);

    keypress(device, 0, SHORT_KEYPRESS_MS);
    CHECK(values(device) == listOf(TYPES[1], {0}));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: The status object is followed while the channel is locked",
                 "[toggle-values]")
{
    ParameterImage image;
    setToggle(image, 0, TYPES[1], 3, Trigger::Closing);
    In2Device device;
    startToggle(device, image, BYTE_1);

    lock(device, 0, LOCKED);
    writeStatus(device, 0, valueOf(TYPES[1], 1));
    lock(device, 0, RELEASED);
    device.moveContact(0, true);
    CHECK(values(device) == listOf(TYPES[1], {2}));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: A key that is held at the start does nothing", "[toggle-values]")
{
    ParameterImage image;
    setToggleLong(image, 0, TYPES[1], 3, ACTION_VALUE_1);
    In2Device device;
    image.setWord(ParameterOffset::STARTUP_DELAY, 0);
    device.download(image, toggleObjects(BYTE_1));
    device.setContact(0, true);
    device.powerUp();

    device.advance(LONG_KEYPRESS_MS + MARGIN_MS);
    releaseKey(device, 0);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle values: The delay between switch-overs of a scene is not evaluated",
                 "[toggle-values]")
{
    ParameterImage image;
    setToggle(image, 0, TYPES[2], 2, Trigger::Closing);
    image.setChannelWord(0, ChannelOffset::TIME, 10);
    In2Device device;
    startToggle(device, image, BYTE_1);

    device.moveContact(0, true);
    device.moveContact(0, false);
    device.moveContact(0, true);
    CHECK(values(device) == listOf(TYPES[2], {0, 1}));
}
