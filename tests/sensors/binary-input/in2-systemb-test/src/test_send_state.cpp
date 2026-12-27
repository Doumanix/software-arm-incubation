/*
 *  test_send_state.cpp - The function "Switch": sending the contact state with delay, cycle and after bus power return.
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
    constexpr unsigned MILLISECONDS_PER_SECOND = 1000;
    constexpr unsigned SETTLE_MS = 500;
    constexpr unsigned SLOW_STEP_MS = 1000;
    constexpr unsigned DELAY_S = 2;
    constexpr unsigned DELAY_MS = DELAY_S * MILLISECONDS_PER_SECOND;
    constexpr unsigned CYCLE_S = 3;
    constexpr unsigned CYCLE_MS = CYCLE_S * MILLISECONDS_PER_SECOND;
    constexpr unsigned TOLERANCE_MS = 5; //!< the application runs in steps of 1 ms

    using Values = std::vector<unsigned>;

    /// The objects 0 and 2 of both channels with the flags of the ETS product (the object sends and can be read)
    std::vector<GroupObjectSetup> stateObjects()
    {
        std::vector<GroupObjectSetup> objects;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            objects.push_back(groupObject(channelObject(channel, OBJECT_SWITCH), FLAGS_READ_COMM_TRANS));
            objects.push_back(groupObject(channelObject(channel, OBJECT_ADDITIONAL), FLAGS_COMM_TRANS));
        }
        return objects;
    }

    /// A device that is loaded with @p setup on @p channel and has started with the contacts @p closedAtStart
    void startDevice(In2Device& device, const uint8_t channel, const SendStateSetup& setup,
                     const bool closedAtStart = false)
    {
        ParameterImage image;
        image.setSendState(channel, setup);
        device.download(image, stateObjects());
        if (closedAtStart)
        {
            device.setContact(channel, true);
        }
        device.startUp();
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "The contact state is sent with every contact change", "[state]")
{
    const uint8_t channel = GENERATE(0, 1);
    const SendStateSetup setup = {StateValue::On, StateValue::Off};
    In2Device device;
    startDevice(device, channel, setup);

    device.moveContact(channel, true);
    device.moveContact(channel, false);
    device.moveContact(channel, true);
    CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{1, 0, 1});
}

TEST_CASE_METHOD(In2TestFixture, "The values of the contact states can be swapped", "[state]")
{
    const SendStateSetup setup = {StateValue::Off, StateValue::On};
    In2Device device;
    startDevice(device, 0, setup);

    device.moveContact(0, true);
    device.moveContact(0, false);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{0, 1});
}

TEST_CASE_METHOD(In2TestFixture, "A contact state can send nothing", "[state]")
{
    const bool closedSends = GENERATE(false, true);
    SendStateSetup setup;
    setup.closed = StateValue::On;
    setup.open = StateValue::On;
    if (closedSends)
    {
        setup.open = StateValue::Nothing;
    }
    else
    {
        setup.closed = StateValue::Nothing;
    }
    In2Device device;
    startDevice(device, 0, setup);

    device.moveContact(0, true);
    device.moveContact(0, false);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "The additional object sends the state like the object of the function", "[state]")
{
    const AdditionalObject additional = GENERATE(AdditionalObject::SameValue, AdditionalObject::Inverted);
    SendStateSetup setup;
    setup.additional = additional;
    In2Device device;
    startDevice(device, 1, setup);

    device.moveContact(1, true);
    device.moveContact(1, false);
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == Values{1, 0});
    if (additional == AdditionalObject::SameValue)
    {
        CHECK(device.written(channelObject(1, OBJECT_ADDITIONAL)) == Values{1, 0});
    }
    else
    {
        CHECK(device.written(channelObject(1, OBJECT_ADDITIONAL)) == Values{0, 1});
    }
}

TEST_CASE_METHOD(In2TestFixture, "A send delay holds the contact change back and sends it afterwards", "[state]")
{
    const StateDelay delay = GENERATE(StateDelay::Closing, StateDelay::Both);
    SendStateSetup setup;
    setup.delay = delay;
    setup.delaySeconds = DELAY_S;
    In2Device device;
    startDevice(device, 0, setup);

    device.setContact(0, true);
    device.advance(DEBOUNCE_MS + DELAY_MS - TOLERANCE_MS);
    CHECK(device.sentCount() == 0);
    device.advance(2 * TOLERANCE_MS);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "A send delay for closing does not hold back the opening", "[state]")
{
    SendStateSetup setup;
    setup.delay = StateDelay::Closing;
    setup.delaySeconds = DELAY_S;
    In2Device device;
    startDevice(device, 0, setup, true);

    device.moveContact(0, false);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "A send delay for opening holds the opening back and not the closing", "[state]")
{
    SendStateSetup setup;
    setup.delay = StateDelay::Opening;
    setup.delaySeconds = DELAY_S;
    In2Device device;
    startDevice(device, 1, setup);

    device.moveContact(1, true);
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == Values{1});
    device.setContact(1, false);
    device.advance(DEBOUNCE_MS + DELAY_MS - TOLERANCE_MS);
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == Values{1});
    device.advance(2 * TOLERANCE_MS);
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == Values{1, 0});
}

TEST_CASE_METHOD(In2TestFixture, "The opposite contact change cancels the delayed one", "[state]")
{
    const StateDelay delay = GENERATE(StateDelay::Closing, StateDelay::Both);
    SendStateSetup setup;
    setup.delay = delay;
    setup.delaySeconds = DELAY_S;
    In2Device device;
    startDevice(device, 0, setup);

    device.moveContact(0, true);
    device.advance(DELAY_MS / 2);
    device.moveContact(0, false);
    device.advance(2 * DELAY_MS);
    CHECK(device.sentCount() == 0);

    // the next closing is delayed again
    device.moveContact(0, true);
    device.advance(DELAY_MS);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "Cyclic sending repeats the state of the contact", "[state]")
{
    SendStateSetup setup;
    setup.cycleSeconds = CYCLE_S;
    In2Device device;
    startDevice(device, 0, setup);

    device.advance(CYCLE_MS - TOLERANCE_MS);
    CHECK(device.sentCount() == 0);
    device.advance(2 * TOLERANCE_MS);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{0});

    // a contact change is sent at once; the cycle goes on with the new state and is not restarted
    device.advance(CYCLE_MS / 2);
    device.moveContact(0, true);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{0, 1});
    device.advance(CYCLE_MS / 3);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{0, 1});
    device.advance(CYCLE_MS / 3);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{0, 1, 1});
}

TEST_CASE_METHOD(In2TestFixture, "Without cyclic sending the state is sent only with a contact change", "[state]")
{
    In2Device device;
    startDevice(device, 0, SendStateSetup());
    device.advance(CYCLE_MS * 2);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Cyclic sending sends nothing for a state that sends nothing", "[state]")
{
    SendStateSetup setup;
    setup.cycleSeconds = CYCLE_S;
    setup.open = StateValue::Nothing;
    In2Device device;
    startDevice(device, 0, setup);
    device.advance(CYCLE_MS * 2);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "The cycle repeats the state the bus knows while a send delay is running", "[state]")
{
    SendStateSetup setup;
    setup.delay = StateDelay::Closing;
    setup.delaySeconds = CYCLE_S + 1;
    setup.cycleSeconds = CYCLE_S;
    In2Device device;
    startDevice(device, 0, setup);

    device.setContact(0, true);
    device.advance(CYCLE_MS + TOLERANCE_MS);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "The state is sent after the start if the parameter says so", "[state]")
{
    const bool closed = GENERATE(false, true);
    const uint8_t channel = GENERATE(0, 1);
    SendStateSetup setup;
    setup.sendClosedAtStart = true;
    setup.sendOpenAtStart = true;
    ParameterImage image;
    image.setSendState(channel, setup);
    In2Device device;
    device.download(image, stateObjects());
    device.setContact(channel, closed);
    device.powerUpKeepingSent();
    device.advance(DEFAULT_STARTUP_DELAY_S * MILLISECONDS_PER_SECOND - TOLERANCE_MS);
    CHECK(device.written(channelObject(channel, OBJECT_SWITCH)).empty());
    device.advance(2 * TOLERANCE_MS);
    if (closed)
    {
        CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{1});
    }
    else
    {
        CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{0});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Each state has its own parameter for bus power return", "[state]")
{
    const bool closedSends = GENERATE(false, true);
    const bool closedAtStart = GENERATE(false, true);
    SendStateSetup setup;
    setup.sendClosedAtStart = closedSends;
    setup.sendOpenAtStart = !closedSends;
    ParameterImage image;
    image.setSendState(0, setup);
    In2Device device;
    device.download(image, stateObjects());
    device.setContact(0, closedAtStart);
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);
    if (closedSends == closedAtStart)
    {
        CHECK(device.written(channelObject(0, OBJECT_SWITCH)).size() == 1);
    }
    else
    {
        CHECK(device.written(channelObject(0, OBJECT_SWITCH)).empty());
    }
}

TEST_CASE_METHOD(In2TestFixture, "Nothing is sent after the start without the parameter", "[state]")
{
    In2Device device;
    ParameterImage image;
    image.setSendState(0, SendStateSetup());
    device.download(image, stateObjects());
    device.setContact(0, true);
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MILLISECONDS_PER_SECOND);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)).empty());
}

TEST_CASE_METHOD(In2TestFixture, "The object of the state can be read and answers with the last state", "[state]")
{
    In2Device device;
    startDevice(device, 0, SendStateSetup());
    device.moveContact(0, true);
    device.clearSent();
    device.receiveRead(objectAddress(channelObject(0, OBJECT_SWITCH)));
    CHECK(device.sentValues(objectAddress(channelObject(0, OBJECT_SWITCH)), APCI_GROUP_VALUE_RESPONSE_PDU) ==
          Values{1});
}

namespace
{
    constexpr unsigned BULK_STEP_MS = 5000;
    constexpr unsigned NEAR_MS = 2000;
    constexpr unsigned PAST_MS = 3000;
} // namespace

TEST_CASE_METHOD(In2TestFixture, "The cycle counts whole seconds up to 65535, bit 15 is no unit", "[state]")
{
    // 32768 s would be 0 ms if bit 15 selected milliseconds
    const uint16_t seconds = GENERATE(32767, 32768, 65535);
    SendStateSetup setup;
    setup.cycleSeconds = seconds;
    In2Device device;
    startDevice(device, 0, setup);

    device.advance(seconds * MILLISECONDS_PER_SECOND - NEAR_MS, BULK_STEP_MS);
    CHECK(device.sentCount() == 0);
    device.advance(PAST_MS, SLOW_STEP_MS);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "The send delay counts whole seconds up to 65535, bit 15 is no unit", "[state]")
{
    const uint16_t seconds = GENERATE(32767, 32768, 65535);
    SendStateSetup setup;
    setup.delay = StateDelay::Closing;
    setup.delaySeconds = seconds;
    In2Device device;
    startDevice(device, 0, setup);

    device.moveContact(0, true);
    device.advance(seconds * MILLISECONDS_PER_SECOND - NEAR_MS, BULK_STEP_MS);
    CHECK(device.sentCount() == 0);
    device.advance(PAST_MS, SLOW_STEP_MS);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
}
