/*
 *  test_blinds_group.cpp - "Blinds/Shutter": the group control "extra long" of one input and of a pair.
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
    constexpr unsigned LONG_MS = 100;       //!< the time of the long keypress
    constexpr unsigned EXTRA_LONG_MS = 250; //!< the time of the extra long keypress
    constexpr unsigned SHORT_MS = LONG_MS / 2;
    constexpr unsigned REST_EXTRA_LONG_MS = 4000; //!< what an earlier setting of the second channel of a pair may leave
    constexpr unsigned MARGIN_MS = 4;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr uint16_t SINGLE_OBJECT_CONTROL_TIME = MILLISECONDS_FLAG | 1; //!< 8001h, the time of the move at once

    // The direction on all objects of the function
    constexpr unsigned UP = 0;
    constexpr unsigned DOWN = 1;

    using Values = std::vector<unsigned>;
    using Order = std::vector<uint16_t>;

    constexpr uint16_t millisecondsOf(const unsigned milliseconds)
    {
        return static_cast<uint16_t>(MILLISECONDS_FLAG | milliseconds);
    }

    /// The image of two channels with the settings given and the times of the tests. Each single input has the time
    /// for the extra long keypress in its own channel. The ETS writes it for a pair into the first channel only, the
    /// second channel keeps @p restMs, whatever an earlier setting left there.
    ParameterImage blindImage(const uint8_t firstSubType, const uint8_t secondSubType, const unsigned extraMs,
                              const bool pair = false, const unsigned restMs = 0)
    {
        ParameterImage image;
        image.setWord(ParameterOffset::STARTUP_DELAY, 0); // the device starts at once, to save simulated time
        image.setBlinds(0, firstSubType);
        image.setBlinds(1, secondSubType);
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            image.setChannelWord(channel, ChannelOffset::TIME, millisecondsOf(LONG_MS));
            unsigned extraTimeMs = extraMs;
            if (pair && (channel != 0))
            {
                extraTimeMs = restMs;
            }
            uint16_t extraTime = 0;
            if (extraTimeMs != 0)
            {
                extraTime = millisecondsOf(extraTimeMs);
            }
            image.setChannelWord(channel, ChannelOffset::EXTRA_LONG_TIME, extraTime);
        }
        return image;
    }

    /// The device with two inputs that alternate their direction, the objects 3 and 4 linked if @p linked
    void startSingle(In2Device& device, const uint8_t subType, const unsigned extraMs, const bool linked = true)
    {
        device.download(blindImage(subType, subType, extraMs), singleBlindObjects(linked));
        device.powerUp();
    }

    /// The device with a pair, the objects 3 and 4 linked if @p linked
    void startPair(In2Device& device, const uint8_t upCode, const uint8_t downCode, const unsigned extraMs,
                   const bool linked = true, const unsigned restMs = 0)
    {
        device.download(blindImage(upCode, downCode, extraMs, true, restMs), pairBlindObjects(linked));
        device.powerUp();
    }

    Values moves(const In2Device& device)
    {
        return device.written(OBJECT_BLIND_MOVE);
    }

    Values steps(const In2Device& device)
    {
        return device.written(OBJECT_BLIND_STEP);
    }

    Values groupMoves(const In2Device& device)
    {
        return device.written(OBJECT_BLIND_GROUP_MOVE);
    }

    Values groupSteps(const In2Device& device)
    {
        return device.written(OBJECT_BLIND_GROUP_STEP);
    }

    /// The objects the telegrams were sent on, in the order they were sent
    Order sentOn(const In2Device& device)
    {
        Order objects;
        for (const SentTelegram& telegram: device.sentTelegrams())
        {
            for (const uint16_t object:
                 {OBJECT_BLIND_MOVE, OBJECT_BLIND_STEP, OBJECT_BLIND_GROUP_MOVE, OBJECT_BLIND_GROUP_STEP})
            {
                if (telegram.destination == objectAddress(object))
                {
                    objects.push_back(object);
                }
            }
        }
        return objects;
    }

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(OBJECT_LOCK), value);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Blinds group: A key that stays pressed sends the same move on +3", "[blinds-group]")
{
    In2Device device;
    startSingle(device, BlindSubType::ALTERNATING_SHORT_STEP, EXTRA_LONG_MS);

    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS); // the state is up: the move goes down
    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS); // and now up
    CHECK(sentOn(device) ==
          Order{OBJECT_BLIND_MOVE, OBJECT_BLIND_GROUP_MOVE, OBJECT_BLIND_MOVE, OBJECT_BLIND_GROUP_MOVE});
    CHECK(moves(device) == Values{DOWN, UP});
    CHECK(groupMoves(device) == Values{DOWN, UP});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: Each input of a pair moves in its own direction", "[blinds-group]")
{
    const bool upFirst = GENERATE(true, false);
    const uint8_t key = GENERATE(0, 1);
    uint8_t firstCode = BlindSubType::PAIR_SHORT_STEP_UP;
    uint8_t secondCode = BlindSubType::PAIR_SHORT_STEP_DOWN;
    if (!upFirst)
    {
        firstCode = BlindSubType::PAIR_SHORT_STEP_DOWN;
        secondCode = BlindSubType::PAIR_SHORT_STEP_UP;
    }
    In2Device device;
    startPair(device, firstCode, secondCode, EXTRA_LONG_MS);

    device.holdKey(key, EXTRA_LONG_MS + SHORT_MS);
    unsigned expected = DOWN;
    if ((key == 0) == upFirst)
    {
        expected = UP;
    }
    CHECK(moves(device) == Values{expected});
    CHECK(groupMoves(device) == Values{expected});
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE, OBJECT_BLIND_GROUP_MOVE});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: The time counts from the keypress", "[blinds-group]")
{
    In2Device device;
    startSingle(device, BlindSubType::ALTERNATING_SHORT_STEP, EXTRA_LONG_MS);

    device.setContact(0, true);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + LONG_MS + MARGIN_MS);
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE});
    device.advance(EXTRA_LONG_MS - LONG_MS - 2 * MARGIN_MS); // 250 ms after the keypress, not after the move
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE});
    device.advance(2 * MARGIN_MS);
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE, OBJECT_BLIND_GROUP_MOVE});
    device.advance(EXTRA_LONG_MS);
    device.setContact(0, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(sentOn(device).size() == 2); // once, and the release sends nothing
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: A key that is released before the time sends no group move",
                 "[blinds-group]")
{
    In2Device device;
    startSingle(device, BlindSubType::ALTERNATING_SHORT_STEP, EXTRA_LONG_MS);

    device.holdKey(0, LONG_MS + SHORT_MS);
    device.advance(EXTRA_LONG_MS);
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: Without a time there is no extra long keypress", "[blinds-group]")
{
    const bool pair = GENERATE(false, true);
    In2Device device;
    if (pair)
    {
        startPair(device, BlindSubType::PAIR_SHORT_STEP_UP, BlindSubType::PAIR_SHORT_STEP_DOWN, 0);
    }
    else
    {
        startSingle(device, BlindSubType::ALTERNATING_SHORT_STEP, 0);
    }

    device.holdKey(0, EXTRA_LONG_MS + LONG_MS);
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: A time that is not above the long one follows the move",
                 "[blinds-group]")
{
    const unsigned extraMs = GENERATE(as<unsigned>{}, LONG_MS, SHORT_MS);
    In2Device device;
    startSingle(device, BlindSubType::ALTERNATING_SHORT_STEP, extraMs);

    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE, OBJECT_BLIND_GROUP_MOVE});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: A step goes on +1 and +4", "[blinds-group]")
{
    const bool pair = GENERATE(false, true);
    In2Device device;
    if (pair)
    {
        startPair(device, BlindSubType::PAIR_SHORT_STEP_UP, BlindSubType::PAIR_SHORT_STEP_DOWN, EXTRA_LONG_MS);
    }
    else
    {
        startSingle(device, BlindSubType::ALTERNATING_SHORT_STEP, EXTRA_LONG_MS);
    }

    device.holdKey(0, SHORT_MS);
    device.holdKey(0, SHORT_MS);
    if (pair)
    {
        CHECK(steps(device) == Values{UP, UP});
        CHECK(groupSteps(device) == Values{UP, UP});
        device.holdKey(1, SHORT_MS);
        CHECK(groupSteps(device) == Values{UP, UP, DOWN});
    }
    else
    {
        CHECK(steps(device) == Values{DOWN, DOWN}); // the state is up and a step does not change it
        CHECK(groupSteps(device) == Values{DOWN, DOWN});
    }
    size_t expectedTelegrams = 4;
    if (pair)
    {
        expectedTelegrams = 6;
    }
    CHECK(sentOn(device).size() == expectedTelegrams);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: Without linked objects nothing is sent there", "[blinds-group]")
{
    In2Device device;
    startSingle(device, BlindSubType::ALTERNATING_SHORT_STEP, EXTRA_LONG_MS, false);

    device.holdKey(0, SHORT_MS);
    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    CHECK(steps(device) == Values{DOWN});
    CHECK(moves(device) == Values{DOWN});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: The other settings send nothing on +3 and +4", "[blinds-group]")
{
    struct Setting
    {
        uint8_t first;
        uint8_t second;
        bool pair;
    };
    const Setting setting =
            GENERATE(Setting{BlindSubType::ALTERNATING_SHORT_MOVE, BlindSubType::ALTERNATING_SHORT_MOVE, false},
                     Setting{BlindSubType::PAIR_SHORT_MOVE_UP, BlindSubType::PAIR_SHORT_MOVE_DOWN, true},
                     Setting{BlindSubType::PRESSED_UP, BlindSubType::PRESSED_DOWN, false},
                     Setting{BlindSubType::PAIR_PRESSED_UP, BlindSubType::PAIR_PRESSED_DOWN, true});
    In2Device device;
    if (setting.pair)
    {
        startPair(device, setting.first, setting.second, EXTRA_LONG_MS);
    }
    else
    {
        startSingle(device, setting.first, EXTRA_LONG_MS);
    }

    device.holdKey(0, SHORT_MS);
    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    CHECK(groupMoves(device).empty());
    CHECK(groupSteps(device).empty());
    CHECK(device.sentCount() > 0);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: A lock before, between and after the stages", "[blinds-group]")
{
    In2Device device;
    startPair(device, BlindSubType::PAIR_SHORT_STEP_UP, BlindSubType::PAIR_SHORT_STEP_DOWN, EXTRA_LONG_MS);

    lock(device, LOCKED); // before the keypress
    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    CHECK(device.sentCount() == 0);
    lock(device, RELEASED);

    device.setContact(1, true); // between the stages: the key counts as released
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + LONG_MS + SHORT_MS);
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE});
    lock(device, LOCKED);
    device.advance(EXTRA_LONG_MS);
    lock(device, RELEASED);
    device.advance(EXTRA_LONG_MS); // the key is still held: nothing until it is pressed again
    device.setContact(1, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE});

    device.clearSent();
    device.holdKey(1, EXTRA_LONG_MS + SHORT_MS); // after the lock
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE, OBJECT_BLIND_GROUP_MOVE});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: Both keys of a pair held together run their own time", "[blinds-group]")
{
    In2Device device;
    startPair(device, BlindSubType::PAIR_SHORT_STEP_UP, BlindSubType::PAIR_SHORT_STEP_DOWN, EXTRA_LONG_MS);

    device.setContact(0, true);
    device.advance(SHORT_MS);
    device.setContact(1, true);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + EXTRA_LONG_MS - SHORT_MS + MARGIN_MS); // the first time is over
    CHECK(groupMoves(device) == Values{UP});
    device.advance(SHORT_MS);
    CHECK(groupMoves(device) == Values{UP, DOWN});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: Single Object Control of a pair sends as before", "[blinds-group]")
{
    // The settings 0 and 1 with the time 8001h are "short = up/down/stop": the move is sent at once; the objects +3
    // and +4 do not exist then and are not linked, so the group control sends no telegram
    ParameterImage image =
            blindImage(BlindSubType::PAIR_SHORT_STEP_UP, BlindSubType::PAIR_SHORT_STEP_DOWN, EXTRA_LONG_MS, true);
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        image.setChannelWord(channel, ChannelOffset::TIME, SINGLE_OBJECT_CONTROL_TIME);
    }
    In2Device device;
    device.download(image, pairBlindObjects());
    device.powerUp();

    device.holdKey(0, EXTRA_LONG_MS + SHORT_MS);
    device.holdKey(1, SHORT_MS);
    CHECK(moves(device) == Values{UP, DOWN});
    CHECK(steps(device).empty());
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE, OBJECT_BLIND_MOVE});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds group: A pair reads the extra long time from the first channel",
                 "[blinds-group]")
{
    const unsigned restMs = GENERATE(as<unsigned>{}, 0, REST_EXTRA_LONG_MS);
    const uint8_t key = GENERATE(0, 1);
    In2Device device;
    startPair(device, BlindSubType::PAIR_SHORT_STEP_UP, BlindSubType::PAIR_SHORT_STEP_DOWN, EXTRA_LONG_MS, true,
              restMs);

    device.holdKey(key, EXTRA_LONG_MS + SHORT_MS);
    CHECK(sentOn(device) == Order{OBJECT_BLIND_MOVE, OBJECT_BLIND_GROUP_MOVE});
    CHECK(groupMoves(device) == moves(device));
}
