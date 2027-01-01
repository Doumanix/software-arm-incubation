/*
 *  counter_backup.h - The impulses of the counting inputs and the times at which they go into the flash.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_COUNTER_BACKUP_H_
#define IN2_SYSTEMB_COUNTER_BACKUP_H_

#include "counter_journal.h"

#include <sblib/timeout.h>

#include <cstdint>

/**
 * @brief The counts of all channels, outside of the counting functions so that they survive a new download, and the
 *        rules when they are saved in the journal.
 * @details Per channel the impulses (64 bit) and the impulses since the object was sent last. There is room for six
 *          channels in every variant, so the journal has one format. Values that did not change are not saved.
 *
 *          A saving is due 5 minutes after the first change that is not saved, 1 minute after a change by the bus
 *          (reset, setting) or after a download. It then waits for the next counted impulse, at most 10 seconds:
 *          right after an impulse the erase of a flash sector blocks the fewest. It also waits until the bus is at
 *          rest, for the first step and for every one after it; that is given up after 1 minute for the whole saving,
 *          the steps that are left then follow without waiting. The erase and the programming are two steps in
 *          different passes of the main loop. A saving that fails is tried again at the next time.
 *          Before a restart saveNow() saves at once.
 *
 *          The class knows neither the bus nor the parameters: the caller tells whether the bus is at rest and does
 *          every step with the bus paused.
 */
class CounterBackup
{
public:
    static constexpr uint8_t CHANNELS = 6; //!< channels that have room in the journal

    /// Why the values changed
    enum class Cause : uint8_t
    {
        Impulse, //!< an impulse was counted
        Other    //!< the bus reset or set the count, or a download changed the settings
    };

    /// Reads the newest values of the journal in @p region, or starts with 0 if it has none; forgets the times
    void begin(const CounterJournalRegion& region);

    [[nodiscard]] int64_t impulses(uint8_t channel) const;
    [[nodiscard]] uint32_t sinceSend(uint8_t channel) const;

    /// A value of @p channel is now @p newImpulses and @p newSinceSend; starts a time if they differ from the saved
    void update(uint8_t channel, int64_t newImpulses, uint32_t newSinceSend, Cause cause);

    /**
     * @brief Call it in every pass of the main loop.
     * @param busQuiet  the bus is at rest and no connection is open
     * @return true if the caller is to do the next flash step now: step() between Bus::pause() and Bus::resume()
     */
    [[nodiscard]] bool poll(bool busQuiet);

    /// Does the next flash operation of the saving that poll() asked for
    void step();

    /// Saves the changed values now, in one go; for the moment before a restart
    void saveNow();

private:
    enum class Phase : uint8_t
    {
        Idle,        //!< no saving is due
        WaitImpulse, //!< due, waits for the next impulse
        WaitBus,     //!< waits for the bus to rest
        Saving       //!< the steps are running
    };

    void serialize(uint8_t* data) const;
    void startSaving();
    [[nodiscard]] bool isDue();
    void beginWaiting();
    [[nodiscard]] bool busWaitOver();

    CounterJournal journal;
    int64_t channelImpulses[CHANNELS] = {};
    uint32_t channelSinceSend[CHANNELS] = {};
    bool dirty = false; //!< values differ from the journal
    bool impulseCounted = false;
    uint32_t changes = 0;      //!< counts every change of a value
    uint32_t savedChanges = 0; //!< changes when the running saving took its data
    Phase phase = Phase::Idle;
    Timeout regularTime;
    Timeout urgentTime;
    Timeout impulseWait;
    Timeout busLimit;
    bool busLimitReached = false; //!< the minute is over: the steps do not wait for the bus any more
};

#endif /* IN2_SYSTEMB_COUNTER_BACKUP_H_ */
