/*
 *  test_short_long.cpp - "Switch/Send values short/long" of one input: the short and the long keypress.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"
#include "value_cases.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned LONG_MS = 100;                           //!< the time for the long keypress
    constexpr uint16_t LONG_TIME = MILLISECONDS_FLAG | LONG_MS; //!< as the ETS writes it
    constexpr unsigned SHORT_MS = LONG_MS / 2;
    constexpr unsigned MARGIN_MS = 4;
    constexpr uint16_t TIME_ADDITIONAL = 0x8000; //!< the time octets of a channel with an additional object
    constexpr uint8_t TRIGGER_BOTH_EDGES = 2;    //!< "closing and opening": no input of this function
    constexpr uint8_t SUB_TYPE_NOT_KNOWN = 30;
    constexpr uint8_t ACTION_NOT_KNOWN = 3;            //!< a code that no action has
    constexpr uint16_t TIME_AS_LOADED_BY_ETS = 0x0000; //!< the ETS offers no time without a long action
    constexpr uint16_t TIME_60_S = 0x003C;             //!< 60 seconds
    constexpr unsigned SHORT_HELD_MS = 400;
    constexpr unsigned BASIC_TIME_MS = 500; //!< the basic time for the long keypress
    constexpr unsigned TEN_SECONDS_MS = 10000;
    constexpr unsigned OVER_A_MINUTE_MS = 61000;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr uint8_t READ_STATUS_AT_START = 0x02; //!< bit 6 of the octet at offset 2004

    using Values = std::vector<unsigned>;
    using Telegrams = std::vector<std::vector<uint8_t>>;

    /// An action and what it sends: the type of the object and the octets of the telegram
    struct ActionCase
    {
        ActionSetup setup;
        uint8_t objectType;
        std::vector<uint8_t> octets;
    };

    /// OFF, ON and every type of a value (the 1 bit type is the code of OFF and ON here, 2 bit once)
    std::vector<ActionCase> actionCases()
    {
        std::vector<ActionCase> cases = {{{ActionCode::OFF, {}}, BIT_1, {0}}, {{ActionCode::ON, {}}, BIT_1, {1}}};
        bool twoBitsDone = false;
        for (const ValueCase& valueCase: valueCases())
        {
            const bool twoBits = (valueCase.setup.type == ValueType::TWO_BITS);
            if ((valueCase.setup.type != ValueType::ONE_BIT) && !(twoBits && twoBitsDone))
            {
                cases.push_back({valueCase.setup, valueCase.objectType, valueCase.setup.octets});
                twoBitsDone = twoBitsDone || twoBits;
            }
        }
        return cases;
    }

    const ActionSetup ACTION_NONE = {ActionCode::NONE, {}};
    const ActionSetup ACTION_ON = {ActionCode::ON, {}};
    const ActionSetup ACTION_OFF = {ActionCode::OFF, {}};
    const ActionSetup ACTION_TOGGLE = {ActionCode::TOGGLE, {}};

    /// The objects 0 to 3 and 5 of both channels: short and long are @p shortType and @p longType
    std::vector<GroupObjectSetup> shortLongObjects(const uint8_t shortType = BIT_1, const uint8_t longType = BIT_1)
    {
        std::vector<GroupObjectSetup> objects;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            objects.push_back(groupObject(channelObject(channel, OBJECT_SWITCH), FLAGS_COMM_TRANS, shortType));
            objects.push_back(groupObject(channelObject(channel, OBJECT_STATUS), FLAGS_WRITE_COMM_TRANS_UPDATE));
            objects.push_back(groupObject(channelObject(channel, OBJECT_LONG), FLAGS_COMM_TRANS, longType));
            objects.push_back(groupObject(channelObject(channel, OBJECT_LONG_STATUS), FLAGS_WRITE_COMM_TRANS_UPDATE));
            objects.push_back(groupObject(channelObject(channel, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
        }
        return objects;
    }

    ParameterImage imageOf(const uint8_t subType, const ActionSetup& shortAction, const ActionSetup& longAction,
                           const Trigger trigger = Trigger::Closing)
    {
        ParameterImage image;
        image.setShortLong(0, {subType, trigger, shortAction, longAction, LONG_TIME});
        return image;
    }

    /// The device with the image loaded and started, the contact of the channel 0 is open
    /// The device with the image loaded; it starts at once, without the start-up delay, to save simulated time
    void startDevice(In2Device& device, const ParameterImage& image, const std::vector<GroupObjectSetup>& objects)
    {
        ParameterImage withoutDelay = image;
        withoutDelay.setWord(ParameterOffset::STARTUP_DELAY, 0);
        device.download(withoutDelay, objects);
        device.powerUp();
    }

    /// The key is held for @p heldMs milliseconds; with the trigger opening the contact is closed when it is not held
    void holdTrigger(In2Device& device, const Trigger trigger, const unsigned heldMs)
    {
        if (trigger == Trigger::Closing)
        {
            device.holdKey(0, heldMs);
            return;
        }
        device.setContact(0, false);
        device.advance(heldMs);
        device.setContact(0, true);
        device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    }

    Values shortSent(const In2Device& device)
    {
        return device.written(channelObject(0, OBJECT_SWITCH));
    }

    Values longSent(const In2Device& device)
    {
        return device.written(channelObject(0, OBJECT_LONG));
    }

    void lock(In2Device& device, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(0, OBJECT_LOCK)), value);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Short long: every code of the short keypress sends its action", "[short-long]")
{
    const uint8_t subType = GENERATE(ShortLongSubType::RELEASED, ShortLongSubType::PRESSED);
    const ActionCase action = GENERATE(from_range(actionCases()));
    In2Device device;
    startDevice(device, imageOf(subType, action.setup, ACTION_NONE), shortLongObjects(action.objectType));

    device.holdKey(0, SHORT_MS);
    CHECK(device.writtenData(channelObject(0, OBJECT_SWITCH)) == Telegrams{action.octets});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Short long: every code of the long keypress sends its action once", "[short-long]")
{
    const uint8_t subType = GENERATE(ShortLongSubType::RELEASED, ShortLongSubType::PRESSED);
    const ActionCase action = GENERATE(from_range(actionCases()));
    In2Device device;
    startDevice(device, imageOf(subType, ACTION_ON, action.setup), shortLongObjects(BIT_1, action.objectType));

    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(device.writtenData(channelObject(0, OBJECT_LONG)) == Telegrams{action.octets});
    if (subType == ShortLongSubType::RELEASED)
    {
        CHECK(device.sentCount() == 1); // "do not send short button"
    }
    else
    {
        CHECK(shortSent(device) == Values{1}); // "send short button": the short value at once, the long one in addition
        CHECK(device.sentCount() == 2);
    }
}

TEST_CASE_METHOD(In2TestFixture, "Short long: A short keypress acts when the key is released or at once",
                 "[short-long]")
{
    const uint8_t subType = GENERATE(ShortLongSubType::RELEASED, ShortLongSubType::PRESSED);
    In2Device device;
    startDevice(device, imageOf(subType, ACTION_ON, ACTION_OFF), shortLongObjects());

    device.moveContact(0, true);
    if (subType == ShortLongSubType::RELEASED)
    {
        CHECK(device.sentCount() == 0);
    }
    else
    {
        CHECK(shortSent(device) == Values{1});
    }
    device.moveContact(0, false);
    CHECK(shortSent(device) == Values{1});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Short long: The time for the long keypress ends at its millisecond", "[short-long]")
{
    const unsigned heldMs = GENERATE(LONG_MS - 1, LONG_MS, LONG_MS + 1);
    const bool isLong = (heldMs >= LONG_MS);
    In2Device device;
    startDevice(device, imageOf(ShortLongSubType::RELEASED, ACTION_ON, ACTION_OFF), shortLongObjects());

    device.holdKey(0, heldMs);
    if (isLong)
    {
        CHECK(shortSent(device).empty());
        CHECK(longSent(device) == Values{0});
    }
    else
    {
        CHECK(shortSent(device) == Values{1});
        CHECK(longSent(device).empty());
    }
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Short long: The long keypress is sent when its time is over, not when released",
                 "[short-long]")
{
    In2Device device;
    startDevice(device, imageOf(ShortLongSubType::RELEASED, ACTION_ON, ACTION_OFF), shortLongObjects());

    device.setContact(0, true);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + LONG_MS - MARGIN_MS);
    CHECK(device.sentCount() == 0);
    device.advance(2 * MARGIN_MS);
    CHECK(longSent(device) == Values{0});
    device.advance(LONG_MS);
    CHECK(device.sentCount() == 1); // once
    device.setContact(0, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.sentCount() == 1); // the release sends nothing
}

TEST_CASE_METHOD(In2TestFixture, "Short long: Toggling has a state for the short and one for the long keypress",
                 "[short-long]")
{
    In2Device device;
    startDevice(device, imageOf(ShortLongSubType::RELEASED, ACTION_TOGGLE, ACTION_TOGGLE), shortLongObjects());

    device.holdKey(0, SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    device.holdKey(0, SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(shortSent(device) == Values{1, 0});
    CHECK(longSent(device) == Values{1, 0});
}

TEST_CASE_METHOD(In2TestFixture, "Short long: The status objects set the state of each toggling separately",
                 "[short-long]")
{
    In2Device device;
    startDevice(device, imageOf(ShortLongSubType::RELEASED, ACTION_TOGGLE, ACTION_TOGGLE), shortLongObjects());

    device.receiveWrite(objectAddress(channelObject(0, OBJECT_STATUS)), 1);
    device.holdKey(0, SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(shortSent(device) == Values{0});
    CHECK(longSent(device) == Values{1});
    device.receiveWrite(objectAddress(channelObject(0, OBJECT_LONG_STATUS)), 1);
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(longSent(device) == Values{1, 0});
    CHECK(shortSent(device) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "Short long: The status of toggling is requested at the start", "[short-long]")
{
    const ActionSetup shortAction = GENERATE(ACTION_TOGGLE, ACTION_ON);
    const ActionSetup longAction = GENERATE(ACTION_TOGGLE, ACTION_ON);
    ParameterImage image = imageOf(ShortLongSubType::PRESSED, shortAction, longAction);
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    In2Device device;
    device.download(image, shortLongObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * 1000);

    const uint16_t shortStatus = objectAddress(channelObject(0, OBJECT_STATUS));
    const uint16_t longStatus = objectAddress(channelObject(0, OBJECT_LONG_STATUS));
    size_t shortRequests = 0;
    if (shortAction.type == ActionCode::TOGGLE)
    {
        shortRequests = 1;
    }
    size_t longRequests = 0;
    if (longAction.type == ActionCode::TOGGLE)
    {
        longRequests = 1;
    }
    CHECK(device.sentCount(shortStatus, APCI_GROUP_VALUE_READ_PDU) == shortRequests);
    CHECK(device.sentCount(longStatus, APCI_GROUP_VALUE_READ_PDU) == longRequests);
}

TEST_CASE_METHOD(In2TestFixture, "Short long: The key is the contact after the closing or the opening", "[short-long]")
{
    const Trigger trigger = GENERATE(Trigger::Closing, Trigger::Opening);
    const uint8_t subType = GENERATE(ShortLongSubType::RELEASED, ShortLongSubType::PRESSED);
    In2Device device;
    device.setContact(0, trigger == Trigger::Opening);
    startDevice(device, imageOf(subType, ACTION_ON, ACTION_OFF, trigger), shortLongObjects());

    holdTrigger(device, trigger, SHORT_MS);
    CHECK(shortSent(device) == Values{1});
    CHECK(longSent(device).empty());
    size_t expectedShorts = 1;
    if (subType == ShortLongSubType::PRESSED)
    {
        expectedShorts = 2;
    }
    holdTrigger(device, trigger, LONG_MS + SHORT_MS);
    CHECK(shortSent(device).size() == expectedShorts);
    CHECK(longSent(device) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "Short long: Both contact changes as the trigger and unknown settings stay silent",
                 "[short-long]")
{
    struct Silence
    {
        uint32_t offset;
        uint8_t value;
    };
    const Silence silence =
            GENERATE(Silence{ChannelOffset::TRIGGER, TRIGGER_BOTH_EDGES}, Silence{ChannelOffset::TRIGGER, 3},
                     Silence{ChannelOffset::SUB_TYPE, SUB_TYPE_NOT_KNOWN}, Silence{ChannelOffset::MAIN_TYPE, 7});
    ParameterImage image = imageOf(ShortLongSubType::PRESSED, ACTION_ON, ACTION_OFF);
    image.setChannelOctet(0, silence.offset, silence.value);
    In2Device device;
    startDevice(device, image, shortLongObjects());

    device.holdKey(0, LONG_MS + SHORT_MS);
    device.holdKey(0, SHORT_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Short long: Without an action for the long keypress a long keypress sends nothing",
                 "[short-long]")
{
    const uint8_t subType = GENERATE(ShortLongSubType::RELEASED, ShortLongSubType::PRESSED);
    In2Device device;
    startDevice(device, imageOf(subType, ACTION_ON, ACTION_NONE), shortLongObjects());

    device.holdKey(0, SHORT_MS);
    CHECK(shortSent(device) == Values{1});
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(shortSent(device) == Values{1, 1}); // without a long action the time does not matter
    CHECK(longSent(device).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Short long: Without a long action the short keypress is sent at the release",
                 "[short-long]")
{
    const ActionCase action = GENERATE(ActionCase{ACTION_ON, BIT_1, {1}}, ActionCase{ACTION_TOGGLE, BIT_1, {1}},
                                       ActionCase{{ValueType::ONE_OCTET, {SOME_OCTET}}, BYTE_1, {SOME_OCTET}});
    const uint16_t time = GENERATE(TIME_AS_LOADED_BY_ETS, TIME_60_S);
    const unsigned heldMs = GENERATE(SHORT_HELD_MS, BASIC_TIME_MS, TEN_SECONDS_MS, OVER_A_MINUTE_MS);
    ParameterImage image = imageOf(ShortLongSubType::RELEASED, action.setup, ACTION_NONE);
    image.setChannelWord(0, ChannelOffset::TIME, time);
    In2Device device;
    startDevice(device, image, shortLongObjects(action.objectType));

    device.setContact(0, true);
    device.advance(heldMs);
    CHECK(device.sentCount() == 0); // nothing while the key is held
    device.setContact(0, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.writtenData(channelObject(0, OBJECT_SWITCH)) == Telegrams{action.octets});
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Short long: A long action that sends nothing still ends the short keypress",
                 "[short-long]")
{
    // an unknown code, and a value that does not fit the object of the long keypress
    const ActionSetup longAction = GENERATE(ActionSetup{ACTION_NOT_KNOWN, {}}, ActionSetup{ValueType::ONE_OCTET, {1}});
    In2Device device;
    startDevice(device, imageOf(ShortLongSubType::RELEASED, ACTION_ON, longAction), shortLongObjects(BIT_1, BIT_2));

    device.holdKey(0, SHORT_MS);
    CHECK(shortSent(device) == Values{1});
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(shortSent(device) == Values{1}); // a keypress that is too long sends nothing, as before
    CHECK(device.sentCount() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Short long: A lock while the key is held stops the short keypress without long",
                 "[short-long]")
{
    In2Device device;
    startDevice(device, imageOf(ShortLongSubType::RELEASED, ACTION_ON, ACTION_NONE), shortLongObjects());

    device.setContact(0, true);
    device.advance(LONG_MS + SHORT_MS);
    lock(device, LOCKED);
    lock(device, RELEASED);
    device.setContact(0, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);

    device.holdKey(0, TEN_SECONDS_MS); // the next long keypress sends again
    CHECK(shortSent(device) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "Short long: A value goes only on an object of its type", "[short-long]")
{
    const uint8_t objectType = GENERATE(BIT_1, BIT_2, BYTE_2);
    In2Device device;
    startDevice(device,
                imageOf(ShortLongSubType::PRESSED, {ValueType::ONE_OCTET, {SOME_OCTET}},
                        {ValueType::ONE_OCTET, {OTHER_OCTET}}),
                shortLongObjects(objectType, objectType));

    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Short long: The time octets of the additional object belong to the other functions",
                 "[short-long]")
{
    ParameterImage image = imageOf(ShortLongSubType::PRESSED, ACTION_ON, ACTION_OFF);
    image.setChannelWord(0, ChannelOffset::TIME, TIME_ADDITIONAL);
    In2Device device;
    startDevice(device, image, shortLongObjects());

    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Short long: A locked input sends nothing and acts after it is pressed again",
                 "[short-long]")
{
    const uint8_t subType = GENERATE(ShortLongSubType::RELEASED, ShortLongSubType::PRESSED);
    In2Device device;
    startDevice(device, imageOf(subType, ACTION_ON, ACTION_OFF), shortLongObjects());

    lock(device, LOCKED); // before the keypress
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(device.sentCount() == 0);

    lock(device, RELEASED);
    device.setContact(0, true); // the lock ends while the key is held after the lock began
    device.advance(SHORT_MS);
    lock(device, LOCKED);
    device.advance(LONG_MS); // between the stages: the long keypress does not come
    lock(device, RELEASED);
    device.setContact(0, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(longSent(device).empty());
    if (subType == ShortLongSubType::RELEASED)
    {
        CHECK(device.sentCount() == 0);
    }

    device.clearSent();
    device.holdKey(0, SHORT_MS); // after the lock
    CHECK(shortSent(device) == Values{1});
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(longSent(device) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "Short long: The status objects are followed while the input is locked",
                 "[short-long]")
{
    In2Device device;
    startDevice(device, imageOf(ShortLongSubType::RELEASED, ACTION_TOGGLE, ACTION_TOGGLE), shortLongObjects());

    lock(device, LOCKED);
    device.receiveWrite(objectAddress(channelObject(0, OBJECT_STATUS)), 1);
    device.receiveWrite(objectAddress(channelObject(0, OBJECT_LONG_STATUS)), 1);
    lock(device, RELEASED);
    device.holdKey(0, SHORT_MS);
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(shortSent(device) == Values{0});
    CHECK(longSent(device) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "Short long: A key that is held at the start does nothing", "[short-long]")
{
    const uint8_t subType = GENERATE(ShortLongSubType::RELEASED, ShortLongSubType::PRESSED);
    In2Device device;
    device.download(imageOf(subType, ACTION_ON, ACTION_OFF), shortLongObjects());
    device.powerUp();
    device.advance(SHORT_MS);
    device.setContact(0, true);
    device.advance(DEFAULT_STARTUP_DELAY_S * 1000 + LONG_MS);
    device.clearSent();
    device.setContact(0, false);
    device.advance(DEFAULT_DEBOUNCE_TIME_MS + MARGIN_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Short long: Another channel works on its own function", "[short-long]")
{
    ParameterImage image = imageOf(ShortLongSubType::RELEASED, ACTION_ON, ACTION_OFF);
    image.setSwitch(1, Trigger::Closing, true);
    In2Device device;
    startDevice(device, image, shortLongObjects());

    device.moveContact(1, true);
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == Values{1});
    CHECK(longSent(device) == Values{0});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Short long: A new download changes the function of the channel", "[short-long]")
{
    In2Device device;
    startDevice(device, imageOf(ShortLongSubType::PRESSED, ACTION_ON, ACTION_OFF), shortLongObjects());
    device.holdKey(0, SHORT_MS);
    REQUIRE(shortSent(device) == Values{1});

    device.stopApplication(); // the download
    ParameterImage switching;
    switching.setSwitch(0, Trigger::Closing, false);
    switching.setWord(ParameterOffset::STARTUP_DELAY, 0);
    device.download(switching, shortLongObjects());
    device.powerUp();
    device.holdKey(0, LONG_MS + SHORT_MS);
    CHECK(shortSent(device) == Values{0}); // the telegrams before the download are gone
    CHECK(longSent(device).empty());
}
