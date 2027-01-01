/*
 *  counter_backup.cpp - The impulses of the counting inputs and the times at which they go into the flash.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_backup.h"

#include "config.h"
#include "parameters.h"

#include <cstring>

namespace
{
    constexpr uint32_t REGULAR_MINUTES = 5;
    constexpr uint32_t IMPULSE_WAIT_SECONDS = 10;

    constexpr uint32_t REGULAR_MS = REGULAR_MINUTES * MILLISECONDS_PER_MINUTE; //!< after the first change not saved
    constexpr uint32_t URGENT_MS = MILLISECONDS_PER_MINUTE; //!< after a change by the bus or a download
    constexpr uint32_t IMPULSE_WAIT_MS = IMPULSE_WAIT_SECONDS * MILLISECONDS_PER_SECOND;
    constexpr uint32_t BUS_LIMIT_MS = MILLISECONDS_PER_MINUTE;

    // The data of the journal: per channel the impulses, then the impulses since the last sending
    constexpr uint32_t IMPULSES_OFFSET = 0;
    constexpr uint32_t SINCE_SEND_OFFSET = sizeof(int64_t);
    constexpr uint32_t RECORD_SIZE = SINCE_SEND_OFFSET + sizeof(uint32_t);
    constexpr uint32_t DATA_SIZE = CounterBackup::CHANNELS * RECORD_SIZE;

    static_assert(DATA_SIZE <= CounterJournal::DATA_SIZE_MAX, "the values of all channels fit into one entry");
    static_assert(CHANNEL_COUNT <= CounterBackup::CHANNELS, "room for every input of every variant");
} // namespace

void CounterBackup::begin(const CounterJournalRegion& region)
{
    std::memset(channelImpulses, 0, sizeof(channelImpulses));
    std::memset(channelSinceSend, 0, sizeof(channelSinceSend));
    dirty = false;
    impulseCounted = false;
    changes = 0;
    savedChanges = 0;
    phase = Phase::Idle;
    regularTime.stop();
    urgentTime.stop();
    impulseWait.stop();
    busLimit.stop();

    journal.begin(region, DATA_SIZE);
    uint8_t data[DATA_SIZE];
    if (!journal.read(data))
    {
        return;
    }
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        std::memcpy(&channelImpulses[channel], data + channel * RECORD_SIZE + IMPULSES_OFFSET, sizeof(int64_t));
        std::memcpy(&channelSinceSend[channel], data + channel * RECORD_SIZE + SINCE_SEND_OFFSET, sizeof(uint32_t));
    }
}

int64_t CounterBackup::impulses(const uint8_t channel) const
{
    return channelImpulses[channel];
}

uint32_t CounterBackup::sinceSend(const uint8_t channel) const
{
    return channelSinceSend[channel];
}

void CounterBackup::update(const uint8_t channel, const int64_t newImpulses, const uint32_t newSinceSend,
                           const Cause cause)
{
    if ((channelImpulses[channel] == newImpulses) && (channelSinceSend[channel] == newSinceSend))
    {
        return;
    }
    channelImpulses[channel] = newImpulses;
    channelSinceSend[channel] = newSinceSend;
    dirty = true;
    changes++;
    impulseCounted = impulseCounted || (cause == Cause::Impulse);
    if (phase != Phase::Idle)
    {
        return; // the saving is due or running: it takes the new values
    }
    if (regularTime.stopped())
    {
        regularTime.start(REGULAR_MS);
    }
    if ((cause == Cause::Other) && urgentTime.stopped())
    {
        urgentTime.start(URGENT_MS);
    }
}

bool CounterBackup::poll(const bool busQuiet)
{
    const bool impulse = impulseCounted;
    impulseCounted = false;
    if (!dirty || !journal.usable())
    {
        return false;
    }
    if ((phase == Phase::Idle) && isDue())
    {
        beginWaiting();
    }
    if ((phase == Phase::WaitImpulse) && (impulse || impulseWait.expired()))
    {
        phase = Phase::WaitBus;
    }
    if ((phase == Phase::Idle) || (phase == Phase::WaitImpulse))
    {
        return false;
    }
    if (!busQuiet && !busWaitOver())
    {
        return false;
    }
    if (phase == Phase::WaitBus)
    {
        startSaving();
    }
    return true;
}

bool CounterBackup::isDue()
{
    const bool regularDue = regularTime.expired();
    const bool urgentDue = urgentTime.expired();
    return regularDue || urgentDue;
}

void CounterBackup::beginWaiting()
{
    regularTime.stop();
    urgentTime.stop();
    impulseWait.start(IMPULSE_WAIT_MS);
    busLimit.start(BUS_LIMIT_MS);
    busLimitReached = false;
    phase = Phase::WaitImpulse;
}

bool CounterBackup::busWaitOver()
{
    if (busLimit.expired()) // it reports the end once
    {
        busLimitReached = true;
    }
    return busLimitReached;
}

void CounterBackup::step()
{
    const CounterJournal::Progress progress = journal.step();
    if (progress == CounterJournal::Progress::Busy)
    {
        return;
    }
    phase = Phase::Idle;
    busLimit.stop();
    if (progress == CounterJournal::Progress::Failed)
    {
        regularTime.start(REGULAR_MS); // the next time
        return;
    }
    dirty = changes != savedChanges;
    if (dirty)
    {
        urgentTime.start(URGENT_MS); // a value changed while the saving ran
    }
}

void CounterBackup::saveNow()
{
    if (!dirty || !journal.usable())
    {
        return;
    }
    uint8_t data[DATA_SIZE];
    serialize(data);
    if (journal.save(data))
    {
        dirty = false;
    }
    phase = Phase::Idle;
    regularTime.stop();
    urgentTime.stop();
    busLimit.stop();
}

void CounterBackup::serialize(uint8_t* data) const
{
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        std::memcpy(data + channel * RECORD_SIZE + IMPULSES_OFFSET, &channelImpulses[channel], sizeof(int64_t));
        std::memcpy(data + channel * RECORD_SIZE + SINCE_SEND_OFFSET, &channelSinceSend[channel], sizeof(uint32_t));
    }
}

void CounterBackup::startSaving()
{
    uint8_t data[DATA_SIZE];
    serialize(data);
    savedChanges = changes;
    journal.start(data);
    phase = Phase::Saving;
}
