/*
 *  test_blinds_pair.cpp - The function "Blinds/Shutter" of two inputs as a pair.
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
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    constexpr unsigned DEBOUNCE_MS = DEFAULT_DEBOUNCE_TIME_MS;
    constexpr unsigned MARGIN_MS = 4;          //!< the application runs in steps of 1 ms
    constexpr unsigned LONG_KEYPRESS_MS = 500; //!< the basic setting of the product, 33268 = 0.5 s
    constexpr unsigned SHORT_KEYPRESS_MS = 100;
    constexpr unsigned COARSE_STEP_MS = 100; //!< for a time of seconds
    constexpr unsigned OFFSET_MS = 50;       //!< between the keys that are held together
    constexpr unsigned MILLISECONDS_200 = 200;
    constexpr unsigned SECONDS_2 = 2;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr unsigned READ_STATUS_AT_START = 0x02; //!< bit 6 of the octet at offset 2004
    constexpr uint8_t LOCK_OCTET_ETS = 255;         //!< what the ETS loads for blinds
    constexpr uint16_t ONE_MILLISECOND = MILLISECONDS_FLAG | 1; //!< 8001h, the time of "Single Object Control"

    // The direction on all objects of the function
    constexpr unsigned UP = 0;
    constexpr unsigned DOWN = 1;

    using Values = std::vector<unsigned>;

    /// The settings of the two inputs of a pair and what a short keypress does
    struct PairSetting
    {
        uint8_t upCode;
        uint8_t downCode;
        bool shortStep; //!< a short keypress steps and a long one moves, else the other way round
    };

    constexpr PairSetting SHORT_STEP{BlindSubType::PAIR_SHORT_STEP_UP, BlindSubType::PAIR_SHORT_STEP_DOWN, true};
    constexpr PairSetting SHORT_MOVE{BlindSubType::PAIR_SHORT_MOVE_UP, BlindSubType::PAIR_SHORT_MOVE_DOWN, false};

    /// The keys of the pair as channels: "up / down" of the ETS is the first input up, "down / up" the second input
    struct PairKeys
    {
        uint8_t up;
        uint8_t down;
    };

    PairKeys pairKeys(const bool upFirst)
    {
        if (upFirst)
        {
            return {0, 1};
        }
        return {1, 0};
    }

    /// The objects of the first channel, the second channel has none
    Values moves(const In2Device& device)
    {
        return device.written(channelObject(0, OBJECT_BLIND_MOVE));
    }

    Values steps(const In2Device& device)
    {
        return device.written(channelObject(0, OBJECT_BLIND_STEP));
    }

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(0, OBJECT_LOCK)), value);
    }

    /// The image of a pair; the second channel holds values that do not belong to the function
    ParameterImage pairImage(const PairSetting& setting, const bool upFirst)
    {
        const PairKeys keys = pairKeys(upFirst);
        ParameterImage image;
        image.setBlinds(keys.up, setting.upCode);
        image.setBlinds(keys.down, setting.downCode);
        image.setChannelOctet(0, ChannelOffset::LOCK, LOCK_OCTET_ETS);
        return image;
    }

    void startPair(In2Device& device, const ParameterImage& image)
    {
        device.download(image, pairBlindObjects());
        device.startUp();
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: a short and a long keypress send the direction of the key",
                 "[blinds-pair]")
{
    const PairSetting setting = GENERATE(SHORT_STEP, SHORT_MOVE);
    const bool upFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(upFirst);
    In2Device device;
    startPair(device, pairImage(setting, upFirst));

    device.holdKey(keys.up, SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 1);
    device.holdKey(keys.down, SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 2);
    device.holdKey(keys.up, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 3);
    device.holdKey(keys.down, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 4);

    // The step and the move do not depend on what was sent before
    if (setting.shortStep)
    {
        CHECK(steps(device) == Values{UP, DOWN});
        CHECK(moves(device) == Values{UP, DOWN});
    }
    else
    {
        CHECK(moves(device) == Values{UP, DOWN});
        CHECK(steps(device) == Values{UP, DOWN});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: the order of the telegrams on the objects of the first channel",
                 "[blinds-pair]")
{
    const bool upFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(upFirst);
    In2Device device;
    startPair(device, pairImage(SHORT_STEP, upFirst));

    device.holdKey(keys.down, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    device.holdKey(keys.up, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    device.holdKey(keys.up, SHORT_KEYPRESS_MS);
    device.holdKey(keys.down, SHORT_KEYPRESS_MS);
    CHECK(moves(device) == Values{DOWN, UP});
    CHECK(steps(device) == Values{UP, DOWN});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: a long keypress acts when the time has passed", "[blinds-pair]")
{
    const PairSetting setting = GENERATE(SHORT_STEP, SHORT_MOVE);
    const bool upFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(upFirst);
    In2Device device;
    startPair(device, pairImage(setting, upFirst));

    device.setContact(keys.down, true);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS - MARGIN_MS);
    CHECK(device.sentCount() == 0);
    device.advance(2 * MARGIN_MS);
    CHECK(device.sentCount() == 1);
    device.advance(LONG_KEYPRESS_MS * 3); // nothing is repeated
    device.setContact(keys.down, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: the time for the long keypress ends exactly at its limit",
                 "[blinds-pair]")
{
    const unsigned heldMs = GENERATE(as<unsigned>{}, LONG_KEYPRESS_MS - 1, LONG_KEYPRESS_MS, LONG_KEYPRESS_MS + 1);
    const uint8_t key = GENERATE(0, 1);
    In2Device device;
    startPair(device, pairImage(SHORT_STEP, true));

    device.holdKey(key, heldMs);
    CHECK(device.sentCount() == 1);
    if (heldMs < LONG_KEYPRESS_MS)
    {
        CHECK(steps(device).size() == 1);
    }
    else
    {
        CHECK(moves(device).size() == 1);
    }
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: each key has its own time for the long keypress", "[blinds-pair]")
{
    ParameterImage image = pairImage(SHORT_STEP, true);
    image.setChannelWord(0, ChannelOffset::TIME, MILLISECONDS_FLAG | MILLISECONDS_200);
    image.setChannelWord(1, ChannelOffset::TIME, SECONDS_2);
    In2Device device;
    startPair(device, image);

    device.holdKey(0, MILLISECONDS_200 + MARGIN_MS);
    device.holdKey(1, MILLISECONDS_200 + MARGIN_MS);
    CHECK(moves(device) == Values{UP});
    CHECK(steps(device) == Values{DOWN});
    device.holdKey(1, SECONDS_2 * MILLISECONDS_PER_SECOND + MARGIN_MS);
    CHECK(moves(device) == Values{UP, DOWN});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: the basic time counts for a key without its own time", "[blinds-pair]")
{
    ParameterImage image = pairImage(SHORT_MOVE, true);
    image.setWord(ParameterOffset::LONG_KEYPRESS_BASIC, SECONDS_2);
    In2Device device;
    startPair(device, image);

    device.holdKey(0, SECONDS_2 * MILLISECONDS_PER_SECOND - MARGIN_MS);
    device.holdKey(1, SECONDS_2 * MILLISECONDS_PER_SECOND + MARGIN_MS);
    CHECK(moves(device) == Values{UP});
    CHECK(steps(device) == Values{DOWN});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: both keys held together act on their own", "[blinds-pair]")
{
    const PairSetting setting = GENERATE(SHORT_STEP, SHORT_MOVE);
    const unsigned heldMs = GENERATE(as<unsigned>{}, SHORT_KEYPRESS_MS, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    In2Device device;
    startPair(device, pairImage(setting, true));

    // The second key follows 50 ms later: both telegrams use the same object, they go out one after the other
    device.setContact(0, true);
    device.advance(OFFSET_MS);
    device.setContact(1, true);
    device.advance(heldMs);
    device.setContact(0, false);
    device.advance(OFFSET_MS);
    device.setContact(1, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 2);
    CHECK(moves(device).size() + steps(device).size() == 2);
    Values sent = moves(device);
    if (setting.shortStep == (heldMs < LONG_KEYPRESS_MS))
    {
        sent = steps(device);
    }
    CHECK(sent == Values{UP, DOWN});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: the values of the other channel do not matter", "[blinds-pair]")
{
    ParameterImage image = pairImage(SHORT_STEP, true);
    image.setChannelOctet(1, ChannelOffset::DARKER_COMMAND, 7);
    image.setChannelOctet(1, ChannelOffset::BRIGHTER_COMMAND, 13);
    image.setChannelOctet(1, ChannelOffset::LOCK, 1);
    In2Device device;
    startPair(device, image);

    device.holdKey(1, SHORT_KEYPRESS_MS);
    CHECK(steps(device) == Values{DOWN});
}

namespace
{
    /// Two inputs set to a function, and which of them acts
    struct Combination
    {
        const char* name;
        uint8_t first;
        uint8_t second;
        bool firstActs;
        bool secondActs;
    };

    /// Presses the key of @p channel short and long, true if the device sent something
    bool keyActs(In2Device& device, const uint8_t channel)
    {
        const size_t before = device.sentCount();
        device.holdKey(channel, SHORT_KEYPRESS_MS);
        device.holdKey(channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
        return device.sentCount() > before;
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: an incomplete, mixed or equal pair stays silent", "[blinds-pair]")
{
    using namespace BlindSubType;
    constexpr uint8_t NOT_BLINDS = 0xFF; //!< the channel keeps the function "Switch" with closing
    const Combination combination = GENERATE(
            Combination{"equal up", PAIR_SHORT_STEP_UP, PAIR_SHORT_STEP_UP, false, false},
            Combination{"equal down", PAIR_SHORT_MOVE_DOWN, PAIR_SHORT_MOVE_DOWN, false, false},
            Combination{"mixed 0 and 2", PAIR_SHORT_STEP_UP, PAIR_SHORT_MOVE_UP, false, false},
            Combination{"mixed 0 and 3", PAIR_SHORT_STEP_UP, PAIR_SHORT_MOVE_DOWN, false, false},
            Combination{"mixed 3 and 0", PAIR_SHORT_MOVE_DOWN, PAIR_SHORT_STEP_UP, false, false},
            Combination{"mixed 1 and 2", PAIR_SHORT_STEP_DOWN, PAIR_SHORT_MOVE_UP, false, false},
            Combination{"mixed 1 and 3", PAIR_SHORT_STEP_DOWN, PAIR_SHORT_MOVE_DOWN, false, false},
            Combination{"no partner 0", PAIR_SHORT_STEP_UP, NOT_BLINDS, false, true},
            Combination{"no partner 1", PAIR_SHORT_STEP_DOWN, NOT_BLINDS, false, true},
            Combination{"no partner 2", NOT_BLINDS, PAIR_SHORT_MOVE_UP, true, false},
            Combination{"no partner 3", NOT_BLINDS, PAIR_SHORT_MOVE_DOWN, true, false},
            Combination{"pair and single 0 and 4", PAIR_SHORT_STEP_UP, ALTERNATING_SHORT_STEP, false, true},
            Combination{"single and pair 6 and 3", ALTERNATING_SHORT_MOVE, PAIR_SHORT_MOVE_DOWN, true, false},
            Combination{"4 and 5 are no pair", ALTERNATING_SHORT_STEP, 5, true, false},
            Combination{"6 and 7 are no pair", 7, ALTERNATING_SHORT_MOVE, false, true},
            Combination{"unknown with a pair", 5, PAIR_SHORT_STEP_DOWN, false, false});
    INFO(combination.name);
    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    image.setSwitch(1, Trigger::Closing, true);
    if (combination.first != NOT_BLINDS)
    {
        image.setBlinds(0, combination.first);
    }
    if (combination.second != NOT_BLINDS)
    {
        image.setBlinds(1, combination.second);
    }
    In2Device device;
    device.download(image, singleBlindObjects());
    device.startUp();

    CHECK(keyActs(device, 0) == combination.firstActs);
    CHECK(keyActs(device, 1) == combination.secondActs);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: a partner that dims or is another function stays silent",
                 "[blinds-pair]")
{
    const bool dimming = GENERATE(true, false);
    const uint8_t blindKey = GENERATE(0, 1);
    const uint8_t otherKey = static_cast<uint8_t>(1 - blindKey);
    ParameterImage image;
    image.setBlinds(blindKey, BlindSubType::PAIR_SHORT_STEP_UP);
    std::vector<GroupObjectSetup> objects = singleBlindObjects();
    if (dimming)
    {
        image.setDimming(otherKey, DimInput::PairDarker);
        objects = singleDimmingObjects();
    }
    In2Device device;
    device.download(image, objects);
    device.startUp();

    CHECK_FALSE(keyActs(device, blindKey));
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: Single Object Control moves at once, one telegram per keypress",
                 "[blinds-pair]")
{
    // "Short = up/down/stop" loads the settings 0 and 1 with the time 8001h: the move comes after 1 ms
    const bool upFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(upFirst);
    ParameterImage image = pairImage(SHORT_STEP, upFirst);
    image.setChannelWord(0, ChannelOffset::TIME, ONE_MILLISECOND);
    image.setChannelWord(1, ChannelOffset::TIME, ONE_MILLISECOND);
    In2Device device;
    startPair(device, image);

    device.setContact(keys.down, true);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(moves(device) == Values{DOWN}); // before the key is released
    device.advance(SHORT_KEYPRESS_MS);
    device.setContact(keys.down, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    device.holdKey(keys.up, SHORT_KEYPRESS_MS);
    CHECK(moves(device) == Values{DOWN, UP});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: the central object gets the same direction as the move",
                 "[blinds-pair]")
{
    // "Long = central object" loads the settings 2 and 3: a short keypress moves, a long one sends to object 2
    const bool upFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(upFirst);
    In2Device device;
    startPair(device, pairImage(SHORT_MOVE, upFirst));

    device.holdKey(keys.up, SHORT_KEYPRESS_MS);
    device.holdKey(keys.down, SHORT_KEYPRESS_MS);
    device.holdKey(keys.up, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    device.holdKey(keys.down, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(moves(device) == Values{UP, DOWN});
    CHECK(steps(device) == Values{UP, DOWN});
    CHECK(device.sentCount() == 4);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: the group control extra long is not supported", "[blinds-pair]")
{
    const unsigned extraLongTime = GENERATE(1, 20);
    ParameterImage image = pairImage(SHORT_STEP, true);
    image.setChannelWord(0, ChannelOffset::DELAY_TIME, extraLongTime);
    In2Device device;
    device.download(image, pairBlindObjects(true));
    device.startUp();

    device.holdKey(0, SHORT_KEYPRESS_MS);
    for (const uint8_t key : {0, 1})
    {
        device.setContact(key, true);
        device.advance((extraLongTime + 1) * MILLISECONDS_PER_SECOND, COARSE_STEP_MS);
        device.setContact(key, false);
        device.advance(DEBOUNCE_MS + MARGIN_MS);
    }
    CHECK(steps(device) == Values{UP});
    CHECK(moves(device) == Values{UP, DOWN});
    CHECK(device.written(OBJECT_BLIND_GROUP_MOVE).empty());
    CHECK(device.written(OBJECT_BLIND_GROUP_STEP).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: a pair does not request a status at the start", "[blinds-pair]")
{
    ParameterImage image = pairImage(SHORT_STEP, true);
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    In2Device device;
    device.download(image, singleBlindObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);

    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        const uint16_t status = objectAddress(channelObject(channel, OBJECT_BLIND_STATUS));
        CHECK(device.sentCount(status, APCI_GROUP_VALUE_READ_PDU) == 0);
    }
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: a key that is held at the start does nothing", "[blinds-pair]")
{
    const uint8_t key = GENERATE(0, 1);
    In2Device device;
    device.download(pairImage(SHORT_MOVE, true), pairBlindObjects());
    device.setContact(key, true);
    device.startUp();

    device.advance(2 * LONG_KEYPRESS_MS);
    device.setContact(key, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);

    device.holdKey(key, SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: a new download with another function changes the keys", "[blinds-pair]")
{
    In2Device device;
    startPair(device, pairImage(SHORT_STEP, true));
    device.holdKey(0, SHORT_KEYPRESS_MS);
    CHECK(steps(device) == Values{UP});

    ParameterImage image;
    image.setBlinds(0, BlindSubType::ALTERNATING_SHORT_MOVE);
    image.setSwitch(1, Trigger::Closing, true);
    device.download(image, singleBlindObjects());
    device.startUp();
    device.clearSent();
    device.holdKey(0, SHORT_KEYPRESS_MS);
    device.holdKey(1, SHORT_KEYPRESS_MS);
    CHECK(moves(device) == Values{DOWN});
    CHECK(steps(device).empty());
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: a lock of the first channel locks both keys", "[blinds-pair]")
{
    const PairSetting setting = GENERATE(SHORT_STEP, SHORT_MOVE);
    const bool upFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(upFirst);
    In2Device device;
    startPair(device, pairImage(setting, upFirst));

    lock(device, LOCKED);
    for (const uint8_t key : {keys.up, keys.down})
    {
        device.holdKey(key, SHORT_KEYPRESS_MS);
        device.holdKey(key, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    }
    CHECK(device.sentCount() == 0);

    lock(device, RELEASED);
    CHECK(device.sentCount() == 0);
    device.holdKey(keys.up, SHORT_KEYPRESS_MS);
    device.holdKey(keys.down, SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: a lock during a long keypress takes the keypress away",
                 "[blinds-pair]")
{
    const uint8_t key = GENERATE(0, 1);
    const unsigned heldMs = GENERATE(as<unsigned>{}, SHORT_KEYPRESS_MS, 2 * LONG_KEYPRESS_MS);
    In2Device device;
    startPair(device, pairImage(SHORT_STEP, true));

    device.setContact(key, true);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    lock(device, LOCKED);
    device.advance(heldMs);
    device.setContact(key, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: a lock during a move does not stop it", "[blinds-pair]")
{
    const uint8_t key = GENERATE(0, 1);
    In2Device device;
    startPair(device, pairImage(SHORT_STEP, true));

    device.setContact(key, true);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS + MARGIN_MS);
    CHECK(moves(device).size() == 1);
    lock(device, LOCKED);
    device.setContact(key, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: a key that is held when the lock ends acts after it is pressed again",
                 "[blinds-pair]")
{
    const uint8_t key = GENERATE(0, 1);
    In2Device device;
    startPair(device, pairImage(SHORT_MOVE, true));

    device.setContact(key, true);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    lock(device, LOCKED);
    device.advance(SHORT_KEYPRESS_MS);
    lock(device, RELEASED);
    device.advance(2 * LONG_KEYPRESS_MS);
    device.setContact(key, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);

    device.holdKey(key, SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pair: a key that is pressed while locked does nothing after the lock ends",
                 "[blinds-pair]")
{
    const uint8_t key = GENERATE(0, 1);
    In2Device device;
    startPair(device, pairImage(SHORT_MOVE, true));

    lock(device, LOCKED);
    device.setContact(key, true);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    lock(device, RELEASED);
    device.advance(2 * LONG_KEYPRESS_MS);
    device.setContact(key, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}
