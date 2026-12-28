/*
 *  test_blinds_pressed.cpp - The function "Blinds/Shutter" with "pressed = move, released = stop".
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
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr unsigned READ_STATUS_AT_START = 0x02; //!< bit 6 of the octet at offset 2004
    constexpr uint8_t LOCK_OCTET_ETS = 255;         //!< what the ETS loads for blinds

    // The direction on all objects of the function
    constexpr unsigned UP = 0;
    constexpr unsigned DOWN = 1;

    using Values = std::vector<unsigned>;

    /// The objects of a channel for one input, the objects of the first channel for a pair
    Values moves(const In2Device& device, const uint8_t channel)
    {
        return device.written(channelObject(channel, OBJECT_BLIND_MOVE));
    }

    Values steps(const In2Device& device, const uint8_t channel)
    {
        return device.written(channelObject(channel, OBJECT_BLIND_STEP));
    }

    void lock(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_LOCK)), value);
    }

    /// The keys of a pair as channels: "up / down" of the ETS is the first input up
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

    /// Both inputs are set to @p first and @p second; the lock octet is the one the ETS loads
    void startBlinds(In2Device& device, const uint8_t first, const uint8_t second)
    {
        ParameterImage image;
        image.setBlinds(0, first);
        image.setBlinds(1, second);
        image.setChannelOctet(0, ChannelOffset::LOCK, LOCK_OCTET_ETS);
        image.setChannelOctet(1, ChannelOffset::LOCK, LOCK_OCTET_ETS);
        device.download(image, singleBlindObjects());
        device.startUp();
    }

    void startPair(In2Device& device, const bool upFirst)
    {
        const PairKeys keys = pairKeys(upFirst);
        ParameterImage image;
        image.setBlinds(keys.up, BlindSubType::PAIR_PRESSED_UP);
        image.setBlinds(keys.down, BlindSubType::PAIR_PRESSED_DOWN);
        image.setChannelOctet(0, ChannelOffset::LOCK, LOCK_OCTET_ETS);
        device.download(image, pairBlindObjects());
        device.startUp();
    }

    void pressKey(In2Device& device, const uint8_t channel)
    {
        device.setContact(channel, true);
        device.advance(DEBOUNCE_MS + MARGIN_MS);
    }

    void releaseKey(In2Device& device, const uint8_t channel)
    {
        device.setContact(channel, false);
        device.advance(DEBOUNCE_MS + MARGIN_MS);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: one input moves when pressed and stops when released",
                 "[blinds-pressed]")
{
    const uint8_t channel = GENERATE(0, 1);
    const bool down = GENERATE(true, false);
    unsigned direction = UP;
    uint8_t subType = BlindSubType::PRESSED_UP;
    if (down)
    {
        direction = DOWN;
        subType = BlindSubType::PRESSED_DOWN;
    }
    In2Device device;
    startBlinds(device, subType, subType);

    pressKey(device, channel);
    CHECK(moves(device, channel) == Values{direction}); // as soon as the key is closed
    CHECK(steps(device, channel).empty());
    device.advance(LONG_KEYPRESS_MS * 4); // nothing is repeated, the time for the long keypress is not used
    CHECK(device.sentCount() == 1);
    releaseKey(device, channel);
    CHECK(moves(device, channel) == Values{direction});
    CHECK(steps(device, channel) == Values{direction}); // the stop has the direction of the key
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: a short keypress sends the move and the stop as well",
                 "[blinds-pressed]")
{
    const uint8_t subType = GENERATE(BlindSubType::PRESSED_UP, BlindSubType::PRESSED_DOWN);
    In2Device device;
    startBlinds(device, subType, subType);

    for (unsigned press = 0; press < 3; press++)
    {
        device.holdKey(0, SHORT_KEYPRESS_MS);
    }
    CHECK(moves(device, 0).size() == 3);
    CHECK(steps(device, 0).size() == 3);
    CHECK(device.sentCount() == 6);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: the status object is not evaluated and not requested",
                 "[blinds-pressed]")
{
    const uint8_t subType = GENERATE(BlindSubType::PRESSED_UP, BlindSubType::PRESSED_DOWN);
    const unsigned status = GENERATE(UP, DOWN);
    ParameterImage image;
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    image.setBlinds(0, subType);
    image.setBlinds(1, subType);
    In2Device device;
    device.download(image, singleBlindObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        const uint16_t address = objectAddress(channelObject(channel, OBJECT_BLIND_STATUS));
        CHECK(device.sentCount(address, APCI_GROUP_VALUE_READ_PDU) == 0);
    }

    device.receiveWrite(objectAddress(channelObject(0, OBJECT_BLIND_STATUS)), status);
    device.clearSent();
    device.holdKey(0, SHORT_KEYPRESS_MS);
    unsigned direction = UP;
    if (subType == BlindSubType::PRESSED_DOWN)
    {
        direction = DOWN;
    }
    CHECK(moves(device, 0) == Values{direction});
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: the keys of a pair send their own direction", "[blinds-pressed]")
{
    const bool upFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(upFirst);
    In2Device device;
    startPair(device, upFirst);

    pressKey(device, keys.up);
    CHECK(moves(device, 0) == Values{UP});
    releaseKey(device, keys.up);
    CHECK(steps(device, 0) == Values{UP});
    pressKey(device, keys.down);
    CHECK(moves(device, 0) == Values{UP, DOWN});
    device.advance(LONG_KEYPRESS_MS * 4);
    releaseKey(device, keys.down);
    CHECK(steps(device, 0) == Values{UP, DOWN});
    CHECK(device.sentCount() == 4);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: while one key of a pair moves the other does nothing",
                 "[blinds-pressed]")
{
    const bool upFirst = GENERATE(true, false);
    const bool upMoves = GENERATE(true, false);
    const PairKeys keys = pairKeys(upFirst);
    uint8_t movingKey = keys.down;
    uint8_t otherKey = keys.up;
    unsigned direction = DOWN;
    if (upMoves)
    {
        movingKey = keys.up;
        otherKey = keys.down;
        direction = UP;
    }
    In2Device device;
    startPair(device, upFirst);

    pressKey(device, movingKey);
    pressKey(device, otherKey);
    device.advance(LONG_KEYPRESS_MS);
    releaseKey(device, otherKey); // not even when it is released
    CHECK(device.sentCount() == 1);
    releaseKey(device, movingKey);
    CHECK(moves(device, 0) == Values{direction});
    CHECK(steps(device, 0) == Values{direction});
    CHECK(device.sentCount() == 2);

    device.holdKey(otherKey, SHORT_KEYPRESS_MS); // the other key works again
    CHECK(device.sentCount() == 4);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: a key that is released first lets the other one go on",
                 "[blinds-pressed]")
{
    const bool upFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(upFirst);
    In2Device device;
    startPair(device, upFirst);

    pressKey(device, keys.up);
    pressKey(device, keys.down);
    releaseKey(device, keys.up);
    CHECK(steps(device, 0) == Values{UP}); // the key that moves stops it
    releaseKey(device, keys.down);
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: both keys closed together: one moves, the other does nothing",
                 "[blinds-pressed]")
{
    const bool upFirst = GENERATE(true, false);
    In2Device device;
    startPair(device, upFirst);

    device.setContact(0, true);
    device.setContact(1, true);
    device.advance(LONG_KEYPRESS_MS);
    device.setContact(0, false);
    device.setContact(1, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(moves(device, 0).size() == 1);
    CHECK(steps(device, 0) == moves(device, 0));
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: a pair needs the other direction of the same function",
                 "[blinds-pressed]")
{
    using namespace BlindSubType;
    struct Combination
    {
        uint8_t first;
        uint8_t second;
        bool firstActs;
        bool secondActs;
    };
    const Combination combination = GENERATE(
            Combination{PAIR_PRESSED_UP, PAIR_PRESSED_UP, false, false},
            Combination{PAIR_PRESSED_DOWN, PAIR_PRESSED_DOWN, false, false},
            Combination{PAIR_PRESSED_UP, PAIR_SHORT_STEP_DOWN, false, false},
            Combination{PAIR_SHORT_MOVE_UP, PAIR_PRESSED_DOWN, false, false},
            Combination{PAIR_PRESSED_UP, PRESSED_DOWN, false, true},
            Combination{PRESSED_UP, PAIR_PRESSED_DOWN, true, false},
            Combination{PAIR_PRESSED_DOWN, PRESSED_UP, false, true},
            Combination{PAIR_PRESSED_UP, 7, false, false},
            Combination{PRESSED_UP, PRESSED_DOWN, true, true},
            Combination{PRESSED_DOWN, PRESSED_UP, true, true},
            Combination{PRESSED_UP, PRESSED_UP, true, true});
    In2Device device;
    startBlinds(device, combination.first, combination.second);

    device.holdKey(0, SHORT_KEYPRESS_MS);
    CHECK((device.sentCount() == 2) == combination.firstActs);
    CHECK((device.sentCount() == 0) == !combination.firstActs);
    device.clearSent();
    device.holdKey(1, SHORT_KEYPRESS_MS);
    CHECK((device.sentCount() == 2) == combination.secondActs);
    CHECK((device.sentCount() == 0) == !combination.secondActs);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: the inputs 10 and 11 are no pair, each one has its own objects",
                 "[blinds-pressed]")
{
    In2Device device;
    startBlinds(device, BlindSubType::PRESSED_UP, BlindSubType::PRESSED_DOWN);

    pressKey(device, 0);
    pressKey(device, 1); // the other input does not wait
    CHECK(moves(device, 0) == Values{UP});
    CHECK(moves(device, 1) == Values{DOWN});
    releaseKey(device, 0);
    releaseKey(device, 1);
    CHECK(steps(device, 0) == Values{UP});
    CHECK(steps(device, 1) == Values{DOWN});
}

namespace
{
    /// An input of the tests: the channel of the key, the channel whose lock object and objects count, the direction
    struct Key
    {
        uint8_t channel;
        uint8_t objectChannel;
        unsigned direction;
    };

    /// Starts one input pair (true) or two inputs that do not form a pair, and returns the key of @p channel
    Key startKey(In2Device& device, const bool pair, const uint8_t channel)
    {
        if (pair)
        {
            startPair(device, true);
            unsigned direction = UP;
            if (channel == 1)
            {
                direction = DOWN;
            }
            return {channel, 0, direction};
        }
        startBlinds(device, BlindSubType::PRESSED_UP, BlindSubType::PRESSED_UP);
        return {channel, channel, UP};
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: a key that is held at the start does nothing", "[blinds-pressed]")
{
    const bool pair = GENERATE(true, false);
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    std::vector<GroupObjectSetup> objects = singleBlindObjects();
    if (pair)
    {
        image.setBlinds(0, BlindSubType::PAIR_PRESSED_UP);
        image.setBlinds(1, BlindSubType::PAIR_PRESSED_DOWN);
        objects = pairBlindObjects();
    }
    else
    {
        image.setBlinds(0, BlindSubType::PRESSED_UP);
        image.setBlinds(1, BlindSubType::PRESSED_DOWN);
    }
    In2Device device;
    device.download(image, objects);
    device.setContact(channel, true);
    device.startUp();

    device.advance(LONG_KEYPRESS_MS);
    releaseKey(device, channel);
    CHECK(device.sentCount() == 0); // no move and no stop

    device.holdKey(channel, SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: a lock stops a move that runs, once", "[blinds-pressed]")
{
    const bool pair = GENERATE(true, false);
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    const Key key = startKey(device, pair, channel);

    pressKey(device, key.channel);
    REQUIRE(moves(device, key.objectChannel) == Values{key.direction});
    lock(device, key.objectChannel, LOCKED);
    CHECK(steps(device, key.objectChannel) == Values{key.direction});
    lock(device, key.objectChannel, LOCKED);
    releaseKey(device, key.channel);
    CHECK(steps(device, key.objectChannel) == Values{key.direction}); // the release sends no second stop
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: a lock during a move stops only the input that moves",
                 "[blinds-pressed]")
{
    In2Device device;
    startBlinds(device, BlindSubType::PRESSED_UP, BlindSubType::PRESSED_DOWN);

    pressKey(device, 0);
    pressKey(device, 1);
    lock(device, 0, LOCKED);
    CHECK(steps(device, 0) == Values{UP});
    CHECK(steps(device, 1).empty());
    releaseKey(device, 1);
    CHECK(steps(device, 1) == Values{DOWN});
    releaseKey(device, 0);
    CHECK(device.sentCount() == 4);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: a locked input sends nothing until it is released",
                 "[blinds-pressed]")
{
    const bool pair = GENERATE(true, false);
    const uint8_t channel = GENERATE(0, 1);
    In2Device device;
    const Key key = startKey(device, pair, channel);

    lock(device, key.objectChannel, LOCKED);
    device.holdKey(key.channel, SHORT_KEYPRESS_MS);
    device.holdKey(key.channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);

    lock(device, key.objectChannel, RELEASED);
    CHECK(device.sentCount() == 0);
    device.holdKey(key.channel, SHORT_KEYPRESS_MS);
    CHECK(moves(device, key.objectChannel) == Values{key.direction});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: a key that is held when the lock ends acts after it is pressed "
                 "again",
                 "[blinds-pressed]")
{
    const bool pair = GENERATE(true, false);
    const uint8_t channel = GENERATE(0, 1);
    const bool pressedBeforeLock = GENERATE(true, false);
    In2Device device;
    const Key key = startKey(device, pair, channel);

    if (pressedBeforeLock)
    {
        pressKey(device, key.channel);
        lock(device, key.objectChannel, LOCKED);
        CHECK(device.sentCount() == 2); // the move and the stop that the lock sends
        device.clearSent();
    }
    else
    {
        lock(device, key.objectChannel, LOCKED);
        pressKey(device, key.channel);
    }
    device.advance(SHORT_KEYPRESS_MS);
    lock(device, key.objectChannel, RELEASED);
    device.advance(2 * LONG_KEYPRESS_MS);
    releaseKey(device, key.channel);
    CHECK(device.sentCount() == 0);

    device.holdKey(key.channel, SHORT_KEYPRESS_MS);
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Blinds pressed: a lock of a pair locks the other key as well", "[blinds-pressed]")
{
    In2Device device;
    startPair(device, true);

    pressKey(device, 0);
    lock(device, 0, LOCKED);
    CHECK(device.sentCount() == 2);
    pressKey(device, 1);
    releaseKey(device, 1);
    releaseKey(device, 0);
    CHECK(device.sentCount() == 2);
}