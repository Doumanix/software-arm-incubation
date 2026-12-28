/*
 *  test_lock.cpp - The function "Switch": the lock object and its behaviour.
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
    constexpr unsigned CYCLE_S = 3;
    constexpr unsigned CYCLE_MS = CYCLE_S * MILLISECONDS_PER_SECOND;
    constexpr unsigned DELAY_S = 2;
    constexpr unsigned DELAY_MS = DELAY_S * MILLISECONDS_PER_SECOND;
    constexpr unsigned TOLERANCE_MS = 5; //!< the application runs in steps of 1 ms
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;

    using Values = std::vector<unsigned>;

    /// The objects 0, 1, 2 and the lock object 5 of both channels
    std::vector<GroupObjectSetup> lockObjects()
    {
        std::vector<GroupObjectSetup> objects;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            objects.push_back(groupObject(channelObject(channel, OBJECT_SWITCH), FLAGS_READ_COMM_TRANS));
            objects.push_back(groupObject(channelObject(channel, OBJECT_STATUS), FLAGS_WRITE_COMM_TRANS_UPDATE));
            objects.push_back(groupObject(channelObject(channel, OBJECT_ADDITIONAL), FLAGS_COMM_TRANS));
            objects.push_back(groupObject(channelObject(channel, OBJECT_LOCK), FLAGS_WRITE_COMM_TRANS_UPDATE));
        }
        return objects;
    }

    void lock(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_LOCK)), value);
    }

    void startDevice(In2Device& device, const ParameterImage& image, const bool closedAtStart = false)
    {
        device.download(image, lockObjects());
        if (closedAtStart)
        {
            device.setContact(0, true);
        }
        device.startUp();
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "A locked switching input sends nothing until it is released", "[lock]")
{
    const uint8_t channel = GENERATE(0, 1);
    ParameterImage image;
    image.setSwitch(channel, Trigger::Closing, true);
    image.setLock(channel, LockBehaviour::NoAction);
    In2Device device;
    startDevice(device, image);

    lock(device, channel, LOCKED);
    device.moveContact(channel, true);
    device.moveContact(channel, false);
    CHECK(device.sentCount() == 0);

    lock(device, channel, RELEASED);
    CHECK(device.sentCount() == 0);
    device.moveContact(channel, true);
    CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "A locked toggling input keeps its state", "[lock]")
{
    ParameterImage image;
    image.setToggle(0, Trigger::Closing);
    image.setLock(0, LockBehaviour::NoAction);
    In2Device device;
    startDevice(device, image);

    device.moveContact(0, true);
    device.moveContact(0, false);
    lock(device, 0, LOCKED);
    device.moveContact(0, true);
    device.moveContact(0, false);
    lock(device, 0, RELEASED);
    device.moveContact(0, true);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1, 0});
}

TEST_CASE_METHOD(In2TestFixture, "The lock object locks a channel whose lock octet is 255, as the ETS loads it",
                 "[lock]")
{
    enum class Function
    {
        Switching,
        Toggling,
        SendState
    };
    const Function function = GENERATE(Function::Switching, Function::Toggling, Function::SendState);
    ParameterImage image;
    if (function == Function::Switching)
    {
        image.setSwitch(0, Trigger::Closing, true);
    }
    else if (function == Function::Toggling)
    {
        image.setToggle(0, Trigger::Closing);
    }
    else
    {
        image.setSendState(0, SendStateSetup());
    }
    In2Device device;
    startDevice(device, image);

    lock(device, 0, LOCKED);
    device.moveContact(0, true);
    device.moveContact(0, false);
    CHECK(device.sentCount() == 0);

    lock(device, 0, RELEASED);
    CHECK(device.sentCount() == 0);
    device.moveContact(0, true);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "A lock does not lock the other channel", "[lock]")
{
    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    image.setLock(0, LockBehaviour::NoAction);
    image.setSwitch(1, Trigger::Closing, true);
    image.setLock(1, LockBehaviour::NoAction);
    In2Device device;
    startDevice(device, image);

    lock(device, 0, LOCKED);
    device.moveContact(0, true);
    device.moveContact(1, true);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)).empty());
    CHECK(device.written(channelObject(1, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "A channel is not locked after the start", "[lock]")
{
    ParameterImage image;
    image.setSwitch(0, Trigger::Closing, true);
    image.setLock(0, LockBehaviour::NoAction);
    In2Device device;
    startDevice(device, image);

    device.moveContact(0, true);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "Locking can send the closed or the open state", "[lock]")
{
    const LockBehaviour behaviour = GENERATE(LockBehaviour::NoAction, LockBehaviour::SendClosed,
                                             LockBehaviour::SendOpen, LockBehaviour::NoActionCycleStops);
    const uint8_t channel = GENERATE(0, 1);
    SendStateSetup setup;
    setup.closed = StateValue::On;
    setup.open = StateValue::Off;
    ParameterImage image;
    image.setSendState(channel, setup);
    image.setLock(channel, behaviour);
    In2Device device;
    startDevice(device, image);

    lock(device, channel, LOCKED);
    if (behaviour == LockBehaviour::SendClosed)
    {
        CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{1});
    }
    else if (behaviour == LockBehaviour::SendOpen)
    {
        CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{0});
    }
    else
    {
        CHECK(device.sentCount() == 0);
    }

    // locking again changes nothing, the release sends nothing
    device.clearSent();
    lock(device, channel, LOCKED);
    lock(device, channel, RELEASED);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "A locked input sending its state ignores contact changes", "[lock]")
{
    SendStateSetup setup;
    ParameterImage image;
    image.setSendState(0, setup);
    image.setLock(0, LockBehaviour::NoAction);
    In2Device device;
    startDevice(device, image);

    lock(device, 0, LOCKED);
    device.moveContact(0, true);
    device.moveContact(0, false);
    device.moveContact(0, true);
    CHECK(device.sentCount() == 0);

    lock(device, 0, RELEASED);
    CHECK(device.sentCount() == 0);
    device.moveContact(0, false);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == Values{0});
}

TEST_CASE_METHOD(In2TestFixture, "The lock ends a running send delay", "[lock]")
{
    SendStateSetup setup;
    setup.delay = StateDelay::Closing;
    setup.delaySeconds = DELAY_S;
    ParameterImage image;
    image.setSendState(0, setup);
    image.setLock(0, LockBehaviour::NoAction);
    In2Device device;
    startDevice(device, image);

    device.moveContact(0, true);
    device.advance(DELAY_MS / 2);
    lock(device, 0, LOCKED);
    device.advance(2 * DELAY_MS);
    lock(device, 0, RELEASED);
    device.advance(2 * DELAY_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "While locked the cycle repeats the state the bus knew at the begin of the lock",
                 "[lock]")
{
    constexpr unsigned AFTER_CYCLE_MS = 100;
    const LockBehaviour behaviour = GENERATE(LockBehaviour::NoAction, LockBehaviour::SendClosed,
                                             LockBehaviour::SendOpen, LockBehaviour::NoActionCycleStops);
    // The contact starts open, with the lock that sends "closed" it starts closed. It changes during the lock.
    const bool closedAtStart = (behaviour == LockBehaviour::SendClosed);
    SendStateSetup setup;
    setup.cycleSeconds = CYCLE_S;
    ParameterImage image;
    image.setSendState(0, setup);
    image.setLock(0, behaviour);
    In2Device device;
    startDevice(device, image, closedAtStart);

    lock(device, 0, LOCKED);
    device.moveContact(0, !closedAtStart);
    device.advance(CYCLE_MS - DEBOUNCE_MS + AFTER_CYCLE_MS);

    // the first cycle: the state sent by the lock, else the state before it; no cycle with the lock that stops it
    Values expected;
    if (behaviour == LockBehaviour::SendClosed)
    {
        expected = {1, 1};
    }
    else if (behaviour == LockBehaviour::SendOpen)
    {
        expected = {0, 0};
    }
    else if (behaviour == LockBehaviour::NoAction)
    {
        expected = {0};
    }
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == expected);

    // the release sends nothing; the next cycle sends the state of the contact
    lock(device, 0, RELEASED);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == expected);
    device.advance(CYCLE_MS + 2 * AFTER_CYCLE_MS);
    expected.push_back(!closedAtStart);
    CHECK(device.written(channelObject(0, OBJECT_SWITCH)) == expected);
}
