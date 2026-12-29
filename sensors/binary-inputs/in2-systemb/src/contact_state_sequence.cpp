/*
 *  contact_state_sequence.cpp - Sending the state of a contact: send delay, cycle, bus power return and lock.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "contact_state_sequence.h"

namespace
{
    // Octets of the parameters of a channel
    constexpr uint32_t TIME_OFFSET = 30;       //!< 16 bit time: the cycle of sending the state, seconds
    constexpr uint32_t OPTIONS_OFFSET = 32;    //!< bit field: cyclic sending, action after bus power return
    constexpr uint32_t DELAY_TIME_OFFSET = 36; //!< 16 bit send delay, seconds

    constexpr uint8_t SUB_TYPE_STATE = 5; //!< sending the contact state, not delayed
    constexpr uint8_t SUB_TYPE_STATE_DELAYED_CLOSED = 8;
    constexpr uint8_t SUB_TYPE_STATE_DELAYED_OPEN = 9;
    constexpr uint8_t SUB_TYPE_STATE_DELAYED_BOTH = 10;

    // Values of the octet at CHANNEL_LOCK_OFFSET
    constexpr uint8_t LOCK_SENDS_CLOSED = 1;
    constexpr uint8_t LOCK_SENDS_OPEN = 2;
    constexpr uint8_t LOCK_STOPS_CYCLE = 4; //!< no action, the cyclic sending is not active while locked

    // Bits of the octet at OPTIONS_OFFSET
    constexpr uint8_t CYCLIC_Pos = 7;
    constexpr uint8_t SEND_CLOSED_AT_START_Pos = 5;
    constexpr uint8_t SEND_OPEN_AT_START_Pos = 4;
} // namespace

bool ContactStateSequence::configure(const ApplicationParameters& parameters, const uint8_t channel,
                                     const uint8_t subType, const bool readLockAction,
                                     ContactStateSender& contactSender)
{
    if (subType == SUB_TYPE_STATE_DELAYED_BOTH)
    {
        delayClosed = true;
        delayOpen = true;
    }
    else if (subType == SUB_TYPE_STATE_DELAYED_CLOSED)
    {
        delayClosed = true;
        delayOpen = false;
    }
    else if (subType == SUB_TYPE_STATE_DELAYED_OPEN)
    {
        delayClosed = false;
        delayOpen = true;
    }
    else if (subType == SUB_TYPE_STATE)
    {
        delayClosed = false;
        delayOpen = false;
    }
    else
    {
        return false;
    }

    sender = &contactSender;
    delayMs = parameters.channelWord(channel, DELAY_TIME_OFFSET) * MILLISECONDS_PER_SECOND;

    const uint8_t options = parameters.channelOctet(channel, OPTIONS_OFFSET);
    sendClosedAtStart = ApplicationParameters::bitSet(options, SEND_CLOSED_AT_START_Pos);
    sendOpenAtStart = ApplicationParameters::bitSet(options, SEND_OPEN_AT_START_Pos);
    cycleMs = 0;
    if (ApplicationParameters::bitSet(options, CYCLIC_Pos))
    {
        cycleMs = parameters.channelWord(channel, TIME_OFFSET) * MILLISECONDS_PER_SECOND;
    }

    lockSendsClosed = false;
    lockSendsOpen = false;
    lockStopsCycle = false;
    if (readLockAction)
    {
        const uint8_t lockOctet = parameters.channelOctet(channel, CHANNEL_LOCK_OFFSET);
        lockSendsClosed = (lockOctet == LOCK_SENDS_CLOSED);
        lockSendsOpen = (lockOctet == LOCK_SENDS_OPEN);
        lockStopsCycle = (lockOctet == LOCK_STOPS_CYCLE);
    }
    return true;
}

void ContactStateSequence::stop()
{
    delay.stop();
    cycle.stop();
}

void ContactStateSequence::start(const bool contactClosed)
{
    busClosed = contactClosed;
    if ((contactClosed && sendClosedAtStart) || (!contactClosed && sendOpenAtStart))
    {
        sendState(contactClosed);
    }
    cycle.start(cycleMs);
}

void ContactStateSequence::edge(const bool closing)
{
    if (delay.started())
    {
        delay.stop(); // the opposite change within the delay cancels the state that waits
        return;
    }

    const bool delayed = (closing && delayClosed) || (!closing && delayOpen);
    if (delayed && (delayMs != 0))
    {
        pendingClosed = closing;
        delay.start(delayMs);
        return;
    }
    commit(closing);
}

void ContactStateSequence::poll()
{
    if (delay.expired())
    {
        commit(pendingClosed);
    }
    if (cycle.expired())
    {
        sendState(busClosed);
        cycle.start(cycleMs);
    }
}

void ContactStateSequence::lockBegins()
{
    delay.stop();
    if (lockStopsCycle)
    {
        cycle.stop();
    }
    // The cycle repeats the state the bus knows when the lock begins: the one this action sends or the last one
    if (lockSendsClosed)
    {
        commit(true);
    }
    else if (lockSendsOpen)
    {
        commit(false);
    }
}

void ContactStateSequence::lockEnds(const bool contactClosed)
{
    busClosed = contactClosed;
    if (lockStopsCycle)
    {
        cycle.start(cycleMs);
    }
}

void ContactStateSequence::commit(const bool closed)
{
    busClosed = closed;
    sendState(closed);
}

void ContactStateSequence::sendState(const bool closed)
{
    sender->sendContactState(closed);
}
