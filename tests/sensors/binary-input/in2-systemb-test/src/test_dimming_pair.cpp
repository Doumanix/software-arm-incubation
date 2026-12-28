/*
 *  test_dimming_pair.cpp - The function "Dimming" of two inputs as a pair.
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
    constexpr unsigned MILLISECONDS_200 = 200;
    constexpr unsigned SECONDS_2 = 2;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr unsigned READ_STATUS_AT_START = 0x02; //!< bit 6 of the octet at offset 2004

    // Values of the relative dimming object with the settings of the product: ETS value 1 and 9
    constexpr unsigned DARKER = 1;
    constexpr unsigned BRIGHTER = 9;
    constexpr unsigned STOP = 0;
    constexpr unsigned ON = 1;
    constexpr unsigned OFF = 0;

    // The other values the ETS keeps in the second channel of a pair, they do not belong to dimming
    constexpr uint8_t OTHER_VALUE_DARKER = 7;
    constexpr uint8_t OTHER_VALUE_BRIGHTER = 13;

    using Values = std::vector<unsigned>;

    /// The keys of the pair: the one that dims brighter and the one that dims darker, as channels
    struct PairKeys
    {
        uint8_t brighter;
        uint8_t darker;
    };

    /// "brighter / darker" of the ETS: the first input dims brighter; "darker / brighter": the second input
    PairKeys pairKeys(const bool brighterFirst)
    {
        if (brighterFirst)
        {
            return {0, 1};
        }
        return {1, 0};
    }

    /// The first object of the pair, objects of the second channel do not exist
    Values commands(const In2Device& device)
    {
        return device.written(channelObject(0, OBJECT_DIM_COMMAND));
    }

    Values switched(const In2Device& device)
    {
        return device.written(channelObject(0, OBJECT_SWITCH));
    }

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(0, OBJECT_LOCK)), value);
    }

    void holdKey(In2Device& device, const uint8_t channel, const unsigned heldMs)
    {
        device.setContact(channel, true);
        device.advance(heldMs);
        device.setContact(channel, false);
        device.advance(DEBOUNCE_MS + MARGIN_MS);
    }

    /// The image of a pair; the second channel holds values that do not belong to dimming
    ParameterImage pairImage(const bool brighterFirst)
    {
        const PairKeys keys = pairKeys(brighterFirst);
        ParameterImage image;
        image.setDimming(keys.brighter, DimInput::PairBrighter);
        image.setDimming(keys.darker, DimInput::PairDarker);
        image.setChannelOctet(1, ChannelOffset::DARKER_COMMAND, OTHER_VALUE_DARKER);
        image.setChannelOctet(1, ChannelOffset::BRIGHTER_COMMAND, OTHER_VALUE_BRIGHTER);
        return image;
    }

    void startPair(In2Device& device, const ParameterImage& image)
    {
        device.download(image, pairDimmingObjects());
        device.startUp();
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "A short keypress of a pair switches ON or OFF", "[dimming-pair]")
{
    const bool brighterFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(brighterFirst);
    In2Device device;
    startPair(device, pairImage(brighterFirst));

    holdKey(device, keys.brighter, SHORT_KEYPRESS_MS);
    holdKey(device, keys.brighter, SHORT_KEYPRESS_MS);
    holdKey(device, keys.darker, SHORT_KEYPRESS_MS);
    holdKey(device, keys.brighter, SHORT_KEYPRESS_MS);
    CHECK(switched(device) == Values{ON, ON, OFF, ON});
    CHECK(commands(device).empty());
}

TEST_CASE_METHOD(In2TestFixture, "A long keypress of a pair dims in the direction of the key and stops",
                 "[dimming-pair]")
{
    const bool brighterFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(brighterFirst);
    In2Device device;
    startPair(device, pairImage(brighterFirst));

    device.setContact(keys.brighter, true);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS - MARGIN_MS);
    CHECK(device.sentCount() == 0);
    device.advance(2 * MARGIN_MS);
    CHECK(commands(device) == Values{BRIGHTER});
    device.advance(LONG_KEYPRESS_MS * 3); // the command is not repeated
    device.setContact(keys.brighter, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(commands(device) == Values{BRIGHTER, STOP});

    holdKey(device, keys.darker, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device) == Values{BRIGHTER, STOP, DARKER, STOP});
    CHECK(switched(device).empty());
}

TEST_CASE_METHOD(In2TestFixture, "The dim commands of a pair are the values of the first channel", "[dimming-pair]")
{
    constexpr uint8_t DARKER_VALUE = 3;
    constexpr uint8_t BRIGHTER_VALUE = 11;
    const bool brighterFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(brighterFirst);
    ParameterImage image = pairImage(brighterFirst);
    image.setChannelOctet(0, ChannelOffset::DARKER_COMMAND, DARKER_VALUE);
    image.setChannelOctet(0, ChannelOffset::BRIGHTER_COMMAND, BRIGHTER_VALUE);
    In2Device device;
    startPair(device, image);

    holdKey(device, keys.brighter, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    holdKey(device, keys.darker, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device) == Values{BRIGHTER_VALUE, STOP, DARKER_VALUE, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "The values in the second channel of a pair have no effect", "[dimming-pair]")
{
    const bool brighterFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(brighterFirst);
    In2Device device;
    startPair(device, pairImage(brighterFirst));

    holdKey(device, keys.brighter, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    holdKey(device, keys.darker, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device) == Values{BRIGHTER, STOP, DARKER, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "Each key of a pair has its own time for the long keypress", "[dimming-pair]")
{
    ParameterImage image = pairImage(true);
    image.setChannelWord(0, ChannelOffset::TIME, MILLISECONDS_FLAG | MILLISECONDS_200);
    image.setChannelWord(1, ChannelOffset::TIME, SECONDS_2);
    In2Device device;
    startPair(device, image);

    holdKey(device, 0, MILLISECONDS_200 + MARGIN_MS);
    holdKey(device, 1, MILLISECONDS_200 + MARGIN_MS);
    CHECK(commands(device) == Values{BRIGHTER, STOP});
    CHECK(switched(device) == Values{OFF});
}

namespace
{
    /// Two inputs set to functions, and which of them acts
    struct Combination
    {
        DimInput first;
        DimInput second;
        bool firstActs;
        bool secondActs;
    };

    /// Presses the key of @p channel short and long, true if the device sent something
    bool keyActs(In2Device& device, const uint8_t channel)
    {
        const size_t before = device.sentCount();
        holdKey(device, channel, SHORT_KEYPRESS_MS);
        holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
        return device.sentCount() > before;
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "An incomplete pair stays silent", "[dimming-pair]")
{
    const Combination combination = GENERATE(
            Combination{DimInput::PairBrighter, DimInput::PairBrighter, false, false},
            Combination{DimInput::PairDarker, DimInput::PairDarker, false, false},
            Combination{DimInput::PairBrighter, DimInput::Single, false, true},
            Combination{DimInput::PairDarker, DimInput::SingleThreshold, false, true},
            Combination{DimInput::PairDarker, DimInput::Steps, false, false},
            Combination{DimInput::Single, DimInput::PairDarker, true, false},
            Combination{DimInput::SingleThreshold, DimInput::PairBrighter, true, false},
            Combination{DimInput::Steps, DimInput::PairBrighter, false, false});
    ParameterImage image;
    image.setDimming(0, combination.first);
    image.setDimming(1, combination.second);
    In2Device device;
    device.download(image, singleDimmingObjects());
    device.startUp();

    CHECK(keyActs(device, 0) == combination.firstActs);
    CHECK(keyActs(device, 1) == combination.secondActs);
}

TEST_CASE_METHOD(In2TestFixture, "A pair with an input of another function stays silent", "[dimming-pair]")
{
    const bool pairFirst = GENERATE(true, false);
    ParameterImage image;
    uint8_t pairKey = 1;
    uint8_t otherKey = 0;
    if (pairFirst)
    {
        pairKey = 0;
        otherKey = 1;
        image.setDimming(pairKey, DimInput::PairBrighter);
    }
    else
    {
        image.setDimming(pairKey, DimInput::PairDarker);
    }
    image.setSwitch(otherKey, Trigger::Closing, true);
    In2Device device;
    device.download(image, singleDimmingObjects());
    device.startUp();

    CHECK_FALSE(keyActs(device, pairKey));
    CHECK(keyActs(device, otherKey));
}

TEST_CASE_METHOD(In2TestFixture, "While one key of a pair dims the other does nothing, not even when released",
                 "[dimming-pair]")
{
    const bool brighterFirst = GENERATE(true, false);
    const bool brighterDims = GENERATE(true, false);
    const PairKeys keys = pairKeys(brighterFirst);
    uint8_t dimmingKey = keys.darker;
    uint8_t otherKey = keys.brighter;
    unsigned command = DARKER;
    unsigned otherValue = ON;
    if (brighterDims)
    {
        dimmingKey = keys.brighter;
        otherKey = keys.darker;
        command = BRIGHTER;
        otherValue = OFF;
    }
    In2Device device;
    startPair(device, pairImage(brighterFirst));

    device.setContact(dimmingKey, true);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS + MARGIN_MS);
    REQUIRE(commands(device) == Values{command});

    holdKey(device, otherKey, SHORT_KEYPRESS_MS);
    holdKey(device, otherKey, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(commands(device) == Values{command});

    // a key that is pressed while the other dims stays ignored after the other has stopped
    device.setContact(otherKey, true);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    device.setContact(dimmingKey, false);
    device.advance(2 * LONG_KEYPRESS_MS);
    CHECK(commands(device) == Values{command, STOP});
    device.setContact(otherKey, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(commands(device) == Values{command, STOP});
    CHECK(switched(device).empty());

    holdKey(device, otherKey, SHORT_KEYPRESS_MS); // the next keypress counts
    CHECK(switched(device) == Values{otherValue});
}

TEST_CASE_METHOD(In2TestFixture, "Two keys that are pressed together dim once, the first channel wins",
                 "[dimming-pair]")
{
    const bool brighterFirst = GENERATE(true, false);
    In2Device device;
    startPair(device, pairImage(brighterFirst));
    unsigned firstChannelCommand = DARKER;
    if (brighterFirst)
    {
        firstChannelCommand = BRIGHTER;
    }

    device.setContact(0, true);
    device.setContact(1, true);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS + MARGIN_MS);
    CHECK(commands(device) == Values{firstChannelCommand});
    device.setContact(0, false);
    device.setContact(1, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(commands(device) == Values{firstChannelCommand, STOP});
    CHECK(switched(device).empty());
}

TEST_CASE_METHOD(In2TestFixture, "A short keypress of one key while the other is held but does not dim yet switches",
                 "[dimming-pair]")
{
    const PairKeys keys = pairKeys(true);
    In2Device device;
    startPair(device, pairImage(true));

    device.setContact(keys.brighter, true);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    holdKey(device, keys.darker, SHORT_KEYPRESS_MS);
    CHECK(switched(device) == Values{OFF});
    device.advance(LONG_KEYPRESS_MS);
    CHECK(commands(device) == Values{BRIGHTER});
    device.setContact(keys.brighter, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(commands(device) == Values{BRIGHTER, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "A key of a pair that is held at the start does nothing", "[dimming-pair]")
{
    const uint8_t channel = GENERATE(0, 1);
    const unsigned heldMs = GENERATE(as<unsigned>{}, SHORT_KEYPRESS_MS, 2 * LONG_KEYPRESS_MS);
    In2Device device;
    device.download(pairImage(true), pairDimmingObjects());
    device.setContact(channel, true);
    device.startUp();

    device.advance(heldMs);
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A pair requests no status at the start", "[dimming-pair]")
{
    ParameterImage image = pairImage(true);
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    In2Device device;
    device.download(image, pairDimmingObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);

    CHECK(device.sentCount(objectAddress(channelObject(0, OBJECT_DIM_STATUS)), APCI_GROUP_VALUE_READ_PDU) == 0);
    CHECK(device.sentCount(objectAddress(channelObject(0, OBJECT_DIM_VALUE)), APCI_GROUP_VALUE_READ_PDU) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "The lock object of the first channel locks both keys of a pair", "[dimming-pair]")
{
    const bool brighterFirst = GENERATE(true, false);
    const PairKeys keys = pairKeys(brighterFirst);
    ParameterImage image = pairImage(brighterFirst);
    image.setLock(0, LockBehaviour::NoAction);
    In2Device device;
    startPair(device, image);

    lock(device, LOCKED);
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        holdKey(device, channel, SHORT_KEYPRESS_MS);
        holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    }
    CHECK(device.sentCount() == 0);

    lock(device, RELEASED);
    holdKey(device, keys.darker, SHORT_KEYPRESS_MS);
    holdKey(device, keys.brighter, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    CHECK(switched(device) == Values{OFF});
    CHECK(commands(device) == Values{BRIGHTER, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "The lock parameter of the first channel decides, not that of the second",
                 "[dimming-pair]")
{
    const bool firstLocks = GENERATE(true, false);
    ParameterImage image = pairImage(true);
    if (firstLocks)
    {
        image.setLock(0, LockBehaviour::NoAction);
    }
    else
    {
        image.setLock(1, LockBehaviour::NoAction);
    }
    In2Device device;
    startPair(device, image);

    lock(device, LOCKED);
    holdKey(device, 0, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    holdKey(device, 1, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS);
    if (firstLocks)
    {
        CHECK(device.sentCount() == 0);
    }
    else
    {
        CHECK(commands(device) == Values{BRIGHTER, STOP, DARKER, STOP});
    }
}

TEST_CASE_METHOD(In2TestFixture, "A lock that begins while a key of a pair dims stops it, once", "[dimming-pair]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image = pairImage(true);
    image.setLock(0, LockBehaviour::NoAction);
    In2Device device;
    startPair(device, image);
    unsigned command = DARKER;
    if (channel == 0)
    {
        command = BRIGHTER;
    }

    device.setContact(channel, true);
    device.advance(DEBOUNCE_MS + LONG_KEYPRESS_MS + MARGIN_MS);
    REQUIRE(commands(device) == Values{command});
    lock(device, LOCKED);
    CHECK(commands(device) == Values{command, STOP});
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(commands(device) == Values{command, STOP});

    lock(device, RELEASED);
    holdKey(device, channel, LONG_KEYPRESS_MS + SHORT_KEYPRESS_MS); // a keypress counts again
    CHECK(commands(device) == Values{command, STOP, command, STOP});
}

TEST_CASE_METHOD(In2TestFixture, "A key of a pair that is held when the lock ends acts after it is pressed again",
                 "[dimming-pair]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image = pairImage(true);
    image.setLock(0, LockBehaviour::NoAction);
    In2Device device;
    startPair(device, image);

    device.setContact(channel, true);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    lock(device, LOCKED);
    lock(device, RELEASED);
    device.advance(2 * LONG_KEYPRESS_MS);
    device.setContact(channel, false);
    device.advance(DEBOUNCE_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}
