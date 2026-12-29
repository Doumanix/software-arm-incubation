/*
 *  test_value_toggle_pair.cpp - The function "Values", subfunction "Toggle values", of two inputs as a pair.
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

    constexpr uint8_t SUB_TYPE_PREVIOUS = 21;
    constexpr uint8_t SUB_TYPE_NEXT = 22;
    constexpr uint8_t SUB_TYPE_PREVIOUS_LONG = 19;
    constexpr uint8_t SUB_TYPE_NEXT_LONG = 20;
    constexpr uint8_t SUB_TYPE_SWITCH = 29;
    constexpr uint8_t MAIN_TYPE_VALUES = 0;
    constexpr uint8_t MAIN_TYPE_DIMMING = 1;
    constexpr uint8_t TRIGGER_OPENING_OCTET = 0;
    constexpr uint8_t TRIGGER_CLOSING_OCTET = 1;
    constexpr uint8_t TRIGGER_NOT_KNOWN = 2;
    constexpr uint32_t SWITCH_MODE_OFFSET = 45;
    constexpr uint8_t OVERRUN_Msk = 0x80;
    constexpr uint32_t COUNT_OFFSET = 2;
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;
    constexpr uint32_t PREVIOUS_ACTION_OFFSET = 22; //!< the long keypress of the input with the setting 19
    constexpr uint32_t NEXT_ACTION_OFFSET = 23;     //!< the long keypress of the input with the setting 20
    constexpr uint32_t LONG_TIME_OFFSET = 36;
    constexpr uint32_t VALUE_STRIDE = 4;
    constexpr uint8_t TYPE_ONE_OCTET = 2;
    constexpr uint8_t TYPE_SCENE = 10;

    constexpr uint8_t ACTION_ZERO = 0;
    constexpr uint8_t ACTION_VALUE_1 = 4;
    constexpr uint8_t ACTION_OFF = 24;
    constexpr uint8_t ACTION_ON = 25;
    constexpr uint8_t ACTION_SAVE_SCENE = 26;

    using Octets = std::vector<uint8_t>;
    using Telegrams = std::vector<Octets>;
    using Values = std::vector<unsigned>;

    /// The settings of the two channels of a pair
    struct PairSettings
    {
        uint8_t first;
        uint8_t second;
    };

    constexpr PairSettings SHORT_NEXT_FIRST = {SUB_TYPE_NEXT, SUB_TYPE_PREVIOUS};
    constexpr PairSettings SHORT_NEXT_SECOND = {SUB_TYPE_PREVIOUS, SUB_TYPE_NEXT};
    constexpr PairSettings LONG_NEXT_FIRST = {SUB_TYPE_NEXT_LONG, SUB_TYPE_PREVIOUS_LONG};
    constexpr PairSettings LONG_NEXT_SECOND = {SUB_TYPE_PREVIOUS_LONG, SUB_TYPE_NEXT_LONG};

    /// The channel of the pair that sends the next value
    uint8_t nextChannel(const PairSettings& settings)
    {
        if ((settings.first == SUB_TYPE_NEXT) || (settings.first == SUB_TYPE_NEXT_LONG))
        {
            return 0;
        }
        return 1;
    }

    /// The channel of the pair that sends the previous value
    uint8_t previousChannel(const PairSettings& settings)
    {
        return static_cast<uint8_t>(1 - nextChannel(settings));
    }

    /// The value @p index of the list: one octet, 0x41 for the first one
    Octets valueOf(const uint8_t index)
    {
        return {static_cast<uint8_t>(0x41 + index)};
    }

    Telegrams listOf(const std::vector<uint8_t>& indices)
    {
        Telegrams telegrams;
        for (const uint8_t index: indices)
        {
            telegrams.push_back(valueOf(index));
        }
        return telegrams;
    }

    /// The objects of a pair: the value, its status, the additional object and the lock of the first channel
    std::vector<GroupObjectSetup> pairObjects()
    {
        return {groupObject(channelObject(0, OBJECT_VALUE), FLAGS_COMM_TRANS, BYTE_1),
                groupObject(channelObject(0, OBJECT_STATUS), FLAGS_WRITE_COMM_TRANS_UPDATE, BYTE_1),
                groupObject(channelObject(0, OBJECT_ADDITIONAL), FLAGS_COMM_TRANS),
                groupObject(channelObject(0, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE)};
    }

    /// What the ETS loads for a pair of @p count values (2 to 4) of 1 octet; the second channel keeps other values,
    /// which do not count
    ParameterImage togglePair(const PairSettings& settings, const uint8_t count, const bool overrun = true,
                              const Trigger keyIs = Trigger::Closing)
    {
        ParameterImage image;
        image.setWord(ParameterOffset::STARTUP_DELAY, 0);
        image.setChannelOctet(0, ChannelOffset::MAIN_TYPE, MAIN_TYPE_VALUES);
        image.setChannelOctet(1, ChannelOffset::MAIN_TYPE, MAIN_TYPE_VALUES);
        image.setChannelOctet(0, ChannelOffset::SUB_TYPE, settings.first);
        image.setChannelOctet(1, ChannelOffset::SUB_TYPE, settings.second);
        image.setChannelOctet(0, COUNT_OFFSET, count - 1);
        image.setChannelOctet(0, OBJECT_TYPE_OFFSET, TYPE_ONE_OCTET);
        image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_OPENING_OCTET);
        if (keyIs == Trigger::Closing)
        {
            image.setChannelOctet(0, ChannelOffset::TRIGGER, TRIGGER_CLOSING_OCTET);
        }
        image.setChannelOctet(0, SWITCH_MODE_OFFSET, 0);
        if (overrun)
        {
            image.setChannelOctet(0, SWITCH_MODE_OFFSET, OVERRUN_Msk);
        }
        for (uint8_t index = 0; index < count; index++)
        {
            image.setChannelOctet(0, ChannelOffset::VALUE + index * VALUE_STRIDE, valueOf(index)[0]);
        }
        image.setChannelWord(0, LONG_TIME_OFFSET, MILLISECONDS_FLAG | LONG_KEYPRESS_MS);

        // The second channel does not count: other values, the other contact change, the other time
        image.setChannelOctet(1, COUNT_OFFSET, 0);
        image.setChannelOctet(1, OBJECT_TYPE_OFFSET, TYPE_SCENE);
        image.setChannelOctet(1, ChannelOffset::TRIGGER, TRIGGER_OPENING_OCTET);
        if (keyIs == Trigger::Opening)
        {
            image.setChannelOctet(1, ChannelOffset::TRIGGER, TRIGGER_CLOSING_OCTET);
        }
        image.setChannelOctet(1, SWITCH_MODE_OFFSET, OVERRUN_Msk);
        if (overrun)
        {
            image.setChannelOctet(1, SWITCH_MODE_OFFSET, 0);
        }
        image.setChannelWord(1, LONG_TIME_OFFSET, MILLISECONDS_FLAG | (10 * LONG_KEYPRESS_MS));
        return image;
    }

    bool restingContact(const Trigger keyIs)
    {
        return keyIs == Trigger::Opening;
    }

    void startPair(In2Device& device, const ParameterImage& image, const Trigger keyIs = Trigger::Closing)
    {
        device.download(image, pairObjects());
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
    void keypress(In2Device& device, const uint8_t channel, const unsigned heldMs,
                  const Trigger keyIs = Trigger::Closing)
    {
        pressKey(device, channel, keyIs);
        device.advance(heldMs);
        releaseKey(device, channel, keyIs);
        device.advance(DEBOUNCE_MS + MARGIN_MS);
    }

    Telegrams values(const In2Device& device)
    {
        return device.writtenData(channelObject(0, OBJECT_VALUE));
    }

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(0, OBJECT_LOCK)), value);
    }

    void writeStatus(In2Device& device, const uint8_t index)
    {
        device.receiveWriteData(objectAddress(channelObject(0, OBJECT_STATUS)), valueOf(index));
    }
} // namespace


TEST_CASE_METHOD(In2TestFixture, "Toggle pair: The input next goes up and the input previous goes down",
                 "[toggle-pair]")
{
    const PairSettings settings = GENERATE(SHORT_NEXT_FIRST, SHORT_NEXT_SECOND, LONG_NEXT_FIRST, LONG_NEXT_SECOND);
    In2Device device;
    startPair(device, togglePair(settings, 3));
    const uint8_t next = nextChannel(settings);
    const uint8_t previous = previousChannel(settings);

    keypress(device, next, SHORT_KEYPRESS_MS);
    keypress(device, next, SHORT_KEYPRESS_MS);
    keypress(device, previous, SHORT_KEYPRESS_MS);
    keypress(device, previous, SHORT_KEYPRESS_MS); // before the first value: the last one (overrun)
    keypress(device, next, SHORT_KEYPRESS_MS);     // after the last value: the first one (overrun)
    CHECK(values(device) == listOf({0, 1, 0, 2, 0}));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: Without a known place next sends the first and previous the last value",
                 "[toggle-pair]")
{
    const uint8_t count = GENERATE(as<uint8_t>{}, 2, 3, 4);
    const bool next = GENERATE(true, false);
    const bool overrun = GENERATE(true, false);
    In2Device device;
    startPair(device, togglePair(SHORT_NEXT_FIRST, count, overrun));

    uint8_t channel = 1;
    if (next)
    {
        channel = 0;
    }
    keypress(device, channel, SHORT_KEYPRESS_MS);
    if (next)
    {
        CHECK(values(device) == listOf({0}));
    }
    else
    {
        CHECK(values(device) == listOf({static_cast<uint8_t>(count - 1)}));
    }
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: At the ends the last value stays (limit stop)", "[toggle-pair]")
{
    const PairSettings settings = GENERATE(SHORT_NEXT_FIRST, LONG_NEXT_SECOND);
    In2Device device;
    startPair(device, togglePair(settings, 3, false));
    const uint8_t next = nextChannel(settings);
    const uint8_t previous = previousChannel(settings);

    for (uint8_t press = 0; press < 4; press++)
    {
        keypress(device, next, SHORT_KEYPRESS_MS);
    }
    for (uint8_t press = 0; press < 4; press++)
    {
        keypress(device, previous, SHORT_KEYPRESS_MS);
    }
    CHECK(values(device) == listOf({0, 1, 2, 2, 1, 0, 0, 0}));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: The contact change of the first channel counts for both inputs",
                 "[toggle-pair]")
{
    const Trigger keyIs = GENERATE(Trigger::Closing, Trigger::Opening);
    In2Device device;
    startPair(device, togglePair(SHORT_NEXT_FIRST, 3, true, keyIs), keyIs);

    keypress(device, 0, SHORT_KEYPRESS_MS, keyIs);
    keypress(device, 1, SHORT_KEYPRESS_MS, keyIs);
    CHECK(values(device) == listOf({0, 2})); // "previous" goes from the first value to the last one (overrun)
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: A short keypress with the long keypress acts when the key is released",
                 "[toggle-pair]")
{
    const PairSettings settings = GENERATE(LONG_NEXT_FIRST, LONG_NEXT_SECOND);
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    startPair(device, togglePair(settings, 3));

    pressKey(device, channel);
    device.advance(DEBOUNCE_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);
    releaseKey(device, channel);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: The input 19 takes the action at offset 22, the input 20 the one at 23",
                 "[toggle-pair]")
{
    const PairSettings settings = GENERATE(LONG_NEXT_FIRST, LONG_NEXT_SECOND);
    ParameterImage image = togglePair(settings, 3);
    image.setChannelOctet(0, PREVIOUS_ACTION_OFFSET, ACTION_VALUE_1); // the first value
    image.setChannelOctet(0, NEXT_ACTION_OFFSET, ACTION_VALUE_1 + 2); // the third value
    In2Device device;
    startPair(device, image);

    keypress(device, previousChannel(settings), LONG_KEYPRESS_MS + MARGIN_MS);
    keypress(device, nextChannel(settings), LONG_KEYPRESS_MS + MARGIN_MS);
    CHECK(values(device) == listOf({0, 2}));
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: The time of the first channel ends the long keypress at its limit",
                 "[toggle-pair]")
{
    const unsigned heldMs = GENERATE(as<unsigned>{}, LONG_KEYPRESS_MS - 1, LONG_KEYPRESS_MS, LONG_KEYPRESS_MS + 1);
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image = togglePair(LONG_NEXT_FIRST, 3);
    image.setChannelOctet(0, PREVIOUS_ACTION_OFFSET, ACTION_VALUE_1 + 1);
    image.setChannelOctet(0, NEXT_ACTION_OFFSET, ACTION_VALUE_1 + 2);
    In2Device device;
    startPair(device, image);

    keypress(device, channel, heldMs);
    std::vector<uint8_t> expected = {0}; // a short keypress: the first value going up, the last going down
    if (channel == 1)
    {
        expected = {2};
    }
    if (heldMs >= LONG_KEYPRESS_MS)
    {
        expected = {2}; // the action at offset 23 for the first channel, offset 22 (the second value) otherwise
        if (channel == 1)
        {
            expected = {1};
        }
    }
    CHECK(values(device) == listOf(expected));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: The long keypress sends the value 0, ON, OFF or saves the scene",
                 "[toggle-pair]")
{
    const uint8_t action = GENERATE(as<uint8_t>{}, ACTION_ZERO, ACTION_OFF, ACTION_ON, ACTION_SAVE_SCENE);
    ParameterImage image = togglePair(LONG_NEXT_FIRST, 3);
    image.setChannelOctet(0, OBJECT_TYPE_OFFSET, TYPE_SCENE);
    image.setChannelOctet(0, PREVIOUS_ACTION_OFFSET, action);
    In2Device device;
    device.download(image, pairObjects());
    device.powerUp();

    keypress(device, 0, SHORT_KEYPRESS_MS); // the scene 1 is sent
    keypress(device, 1, LONG_KEYPRESS_MS + MARGIN_MS);
    if (action == ACTION_ZERO)
    {
        CHECK(values(device) == Telegrams{valueOf(0), {0}});
    }
    else if (action == ACTION_SAVE_SCENE)
    {
        CHECK(values(device) == Telegrams{valueOf(0), {static_cast<uint8_t>(valueOf(0)[0] | SAVE_SCENE_Msk)}});
    }
    else
    {
        CHECK(values(device) == listOf({0}));
        const unsigned expectedSwitch = static_cast<unsigned>(action == ACTION_ON);
        CHECK(device.written(channelObject(0, OBJECT_ADDITIONAL)) == Values{expectedSwitch});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: An incomplete pair is silent in both channels", "[toggle-pair]")
{
    struct IncompletePair
    {
        uint8_t first;
        uint8_t second;
    };
    const IncompletePair incomplete =
            GENERATE(IncompletePair{SUB_TYPE_NEXT, SUB_TYPE_NEXT_LONG},              // 22 with 20
                     IncompletePair{SUB_TYPE_NEXT, SUB_TYPE_PREVIOUS_LONG},          // 22 with 19
                     IncompletePair{SUB_TYPE_PREVIOUS, SUB_TYPE_NEXT_LONG},          // 21 with 20
                     IncompletePair{SUB_TYPE_PREVIOUS_LONG, SUB_TYPE_NEXT},          // 19 with 22
                     IncompletePair{SUB_TYPE_NEXT, SUB_TYPE_NEXT},                   // two inputs next
                     IncompletePair{SUB_TYPE_PREVIOUS_LONG, SUB_TYPE_PREVIOUS_LONG}, // two inputs previous
                     IncompletePair{SUB_TYPE_NEXT, SUB_TYPE_SWITCH},      // the second channel has another setting
                     IncompletePair{SUB_TYPE_SWITCH, SUB_TYPE_PREVIOUS}); // the first channel has another setting
    In2Device device;
    startPair(device, togglePair({incomplete.first, incomplete.second}, 3));

    keypress(device, 0, LONG_KEYPRESS_MS + MARGIN_MS);
    keypress(device, 1, LONG_KEYPRESS_MS + MARGIN_MS);
    keypress(device, 0, SHORT_KEYPRESS_MS);
    keypress(device, 1, SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: A pair with the other function in a channel is silent", "[toggle-pair]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image = togglePair(SHORT_NEXT_FIRST, 3);
    image.setChannelOctet(channel, ChannelOffset::MAIN_TYPE, MAIN_TYPE_DIMMING);
    In2Device device;
    startPair(device, image);

    keypress(device, 0, SHORT_KEYPRESS_MS);
    keypress(device, 1, SHORT_KEYPRESS_MS);
    CHECK(device.written(channelObject(0, OBJECT_VALUE)).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: A list or a contact change that is not known is silent", "[toggle-pair]")
{
    struct Setting
    {
        uint32_t offset;
        uint8_t value;
    };
    const Setting setting = GENERATE(Setting{COUNT_OFFSET, 0}, Setting{COUNT_OFFSET, 4}, Setting{OBJECT_TYPE_OFFSET, 3},
                                     Setting{ChannelOffset::TRIGGER, TRIGGER_NOT_KNOWN});
    ParameterImage image = togglePair(SHORT_NEXT_FIRST, 3);
    image.setChannelOctet(0, setting.offset, setting.value);
    In2Device device;
    startPair(device, image);

    keypress(device, 0, SHORT_KEYPRESS_MS);
    keypress(device, 1, SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: The status object sets the one place of both inputs", "[toggle-pair]")
{
    In2Device device;
    startPair(device, togglePair(SHORT_NEXT_FIRST, 4));

    writeStatus(device, 1);
    keypress(device, 0, SHORT_KEYPRESS_MS); // next after the second value
    keypress(device, 1, SHORT_KEYPRESS_MS); // previous after the third value
    writeStatus(device, 3);
    keypress(device, 1, SHORT_KEYPRESS_MS);                                          // previous after the fourth value
    device.receiveWriteData(objectAddress(channelObject(0, OBJECT_STATUS)), {0xEE}); // no value: place unknown
    keypress(device, 1, SHORT_KEYPRESS_MS);
    CHECK(values(device) == listOf({2, 1, 2, 3}));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: The status object is requested once at the start if the parameter says",
                 "[toggle-pair]")
{
    const bool requested = GENERATE(true, false);
    ParameterImage image = togglePair(SHORT_NEXT_SECOND, 3);
    if (requested)
    {
        image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    }
    In2Device device;
    device.download(image, pairObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);

    unsigned expected = 0;
    if (requested)
    {
        expected = 1;
    }
    CHECK(device.sentCount(objectAddress(channelObject(0, OBJECT_STATUS)), APCI_GROUP_VALUE_READ_PDU) == expected);
    CHECK(device.sentCount(objectAddress(channelObject(1, OBJECT_STATUS)), APCI_GROUP_VALUE_READ_PDU) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: The lock object of the first channel stops both inputs", "[toggle-pair]")
{
    const PairSettings settings = GENERATE(SHORT_NEXT_FIRST, LONG_NEXT_SECOND);
    In2Device device;
    startPair(device, togglePair(settings, 3));
    const uint8_t next = nextChannel(settings);
    const uint8_t previous = previousChannel(settings);

    lock(device, LOCKED);
    keypress(device, next, LONG_KEYPRESS_MS + MARGIN_MS);
    keypress(device, previous, SHORT_KEYPRESS_MS);
    writeStatus(device, 1); // the status is taken while locked
    CHECK(device.sentCount() == 0);
    lock(device, RELEASED);
    keypress(device, next, SHORT_KEYPRESS_MS);
    CHECK(values(device) == listOf({2}));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: A key of the second input held at the lock acts when pressed again",
                 "[toggle-pair]")
{
    In2Device device;
    startPair(device, togglePair(LONG_NEXT_FIRST, 3));

    pressKey(device, 1);
    device.advance(DEBOUNCE_MS + SHORT_KEYPRESS_MS);
    lock(device, LOCKED);
    device.advance(LONG_KEYPRESS_MS + MARGIN_MS);
    lock(device, RELEASED);
    releaseKey(device, 1);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);

    keypress(device, 1, SHORT_KEYPRESS_MS);
    CHECK(values(device) == listOf({2}));
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: A key that is held at the start does nothing", "[toggle-pair]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image = togglePair(LONG_NEXT_FIRST, 3);
    In2Device device;
    device.download(image, pairObjects());
    device.setContact(channel, true);
    device.powerUp();

    device.advance(LONG_KEYPRESS_MS + MARGIN_MS);
    releaseKey(device, channel);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

namespace
{
    /// A setting of the first channel that makes the list invalid
    struct InvalidList
    {
        uint32_t offset;
        uint8_t value;
    };

    /// Every way to use the pair: short keypress, long keypress and the status object
    void useBothInputs(In2Device& device)
    {
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            keypress(device, channel, SHORT_KEYPRESS_MS);
            keypress(device, channel, LONG_KEYPRESS_MS + MARGIN_MS);
        }
        writeStatus(device, 1);
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            keypress(device, channel, SHORT_KEYPRESS_MS);
        }
    }

    ParameterImage invalidPair(const PairSettings& settings, const InvalidList& invalid)
    {
        ParameterImage image = togglePair(settings, 3);
        image.setChannelOctet(0, PREVIOUS_ACTION_OFFSET, ACTION_VALUE_1);
        image.setChannelOctet(0, NEXT_ACTION_OFFSET, ACTION_VALUE_1 + 1);
        image.setChannelOctet(0, invalid.offset, invalid.value);
        return image;
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: A list that is not valid silences both inputs", "[toggle-pair]")
{
    const PairSettings settings = GENERATE(SHORT_NEXT_FIRST, SHORT_NEXT_SECOND, LONG_NEXT_FIRST, LONG_NEXT_SECOND);
    const InvalidList invalid = GENERATE(InvalidList{COUNT_OFFSET, 0}, InvalidList{COUNT_OFFSET, 4},
                                         InvalidList{OBJECT_TYPE_OFFSET, 0}, InvalidList{OBJECT_TYPE_OFFSET, 3});
    ParameterImage image = invalidPair(settings, invalid);
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    In2Device device;
    device.download(image, pairObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);
    CHECK(device.sentCount() == 0); // no request of the status object either

    useBothInputs(device);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Toggle pair: A new download with a list that is not valid keeps no old value",
                 "[toggle-pair]")
{
    const PairSettings settings = GENERATE(SHORT_NEXT_FIRST, SHORT_NEXT_SECOND, LONG_NEXT_FIRST, LONG_NEXT_SECOND);
    const InvalidList invalid = GENERATE(InvalidList{COUNT_OFFSET, 0}, InvalidList{OBJECT_TYPE_OFFSET, 3});
    In2Device device;
    startPair(device, togglePair(settings, 3));
    keypress(device, nextChannel(settings), SHORT_KEYPRESS_MS);
    keypress(device, previousChannel(settings), SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 2);

    device.download(invalidPair(settings, invalid), pairObjects());
    device.powerUp();
    device.clearSent();
    useBothInputs(device);
    CHECK(device.sentCount() == 0);
}
