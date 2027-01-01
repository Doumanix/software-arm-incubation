/*
 *  test_counter_backup.cpp - The times at which the counts go into the flash, with the time set by the test.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_backup.h"
#include "in2_fixture.h"

#include <sblib/internal/iap.h>

#include "iap_emu.h"

#include <cstring>

#include <catch.hpp> // If possible, include catch.hpp as last header

extern void setMillis(unsigned int newSystemTime);

namespace
{
    constexpr unsigned MS_PER_SECOND = 1000;
    constexpr unsigned SECONDS_PER_MINUTE = 60;
    constexpr unsigned MS_PER_MINUTE = SECONDS_PER_MINUTE * MS_PER_SECOND;
    constexpr unsigned REGULAR_MINUTES = 5;       //!< the time after the first change that is not saved
    constexpr unsigned IMPULSE_WAIT_SECONDS = 10; //!< the wait for the next impulse
    constexpr unsigned REGULAR_MS = REGULAR_MINUTES * MS_PER_MINUTE;
    constexpr unsigned URGENT_MS = MS_PER_MINUTE; //!< after a change by the bus or a download
    constexpr unsigned IMPULSE_WAIT_MS = IMPULSE_WAIT_SECONDS * MS_PER_SECOND;
    constexpr unsigned BUS_LIMIT_MS = MS_PER_MINUTE;
    constexpr uint8_t CHANNEL = 2;
    constexpr uint8_t OTHER_CHANNEL = 5; //!< the last one of the journal
    constexpr int64_t IMPULSES = 1234567890123;
    constexpr uint32_t SINCE_SEND = 7;
    constexpr uint32_t JOURNAL_FIRST_SECTOR = 8;
    constexpr uint32_t JOURNAL_SECTORS = 3;
    constexpr uint32_t PAGES_PER_SECTOR = FLASH_SECTOR_SIZE / FLASH_PAGE_SIZE;
    constexpr uint8_t FLASH_BLANK = 0xFF;

    using Cause = CounterBackup::Cause;

    CounterJournalRegion region()
    {
        return {iapAddressOfSector(JOURNAL_FIRST_SECTOR), JOURNAL_SECTORS};
    }

    /// A blank flash, the time 0 and a backup that holds nothing
    void startBackup(CounterBackup& backup, const CounterJournalRegion& journalRegion)
    {
        IAP_Init_Flash(FLASH_BLANK);
        std::memset(iap_calls, 0, sizeof(iap_calls));
        iap_fail_countdown = 0;
        iap_fail_all = false;
        setMillis(0);
        backup.begin(journalRegion);
    }

    /// The request of poll() at the time @p now with a bus that is at rest or not
    bool pollAt(CounterBackup& backup, const unsigned now, const bool busQuiet)
    {
        setMillis(now);
        return backup.poll(busQuiet);
    }

    /// Gives a backup that has begun on the region what the flash holds now
    CounterBackup reloaded()
    {
        CounterBackup backup;
        backup.begin(region());
        return backup;
    }

    unsigned flashOperations()
    {
        return static_cast<unsigned>(iap_calls[I_ERASE] + iap_calls[I_RAM2FLASH]);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture,
                 "Backup: the first change is saved 5 minutes later, when an impulse comes or after 10 s", "[counter]")
{
    CounterBackup backup;
    startBackup(backup, region());
    const bool impulseComes = GENERATE(false, true);
    static_cast<void>(pollAt(backup, 0, true));
    backup.update(CHANNEL, IMPULSES, SINCE_SEND, Cause::Impulse);
    static_cast<void>(pollAt(backup, 1, true)); // the impulse of the change is used up
    CHECK_FALSE(pollAt(backup, REGULAR_MS - 1, true));

    // due: it waits for the next impulse
    CHECK_FALSE(pollAt(backup, REGULAR_MS, true));
    CHECK(flashOperations() == 0);
    if (impulseComes)
    {
        backup.update(CHANNEL, IMPULSES + 1, SINCE_SEND + 1, Cause::Impulse);
        CHECK(pollAt(backup, REGULAR_MS + 1, true));
    }
    else
    {
        CHECK_FALSE(pollAt(backup, REGULAR_MS + IMPULSE_WAIT_MS - 1, true));
        CHECK(pollAt(backup, REGULAR_MS + IMPULSE_WAIT_MS, true));
    }
    backup.step();
    CHECK(flashOperations() == 1);

    // saved: nothing more is due
    CHECK_FALSE(pollAt(backup, REGULAR_MS + IMPULSE_WAIT_MS + 1, true));
    CHECK_FALSE(pollAt(backup, 10 * REGULAR_MS, true));
    CHECK(flashOperations() == 1);
    int64_t expectedImpulses = IMPULSES;
    uint32_t expectedSinceSend = SINCE_SEND;
    if (impulseComes)
    {
        expectedImpulses++;
        expectedSinceSend++;
    }
    const CounterBackup again = reloaded();
    CHECK(again.impulses(CHANNEL) == expectedImpulses);
    CHECK(again.sinceSend(CHANNEL) == expectedSinceSend);
    CHECK(again.impulses(OTHER_CHANNEL) == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Backup: a change by the bus is saved after 1 minute, the first time stays",
                 "[counter]")
{
    CounterBackup backup;
    startBackup(backup, region());
    backup.update(CHANNEL, IMPULSES, SINCE_SEND, Cause::Impulse);
    setMillis(10 * MS_PER_SECOND);
    backup.update(OTHER_CHANNEL, 0, 1, Cause::Other); // later than the first change, due earlier

    CHECK_FALSE(pollAt(backup, 10 * MS_PER_SECOND + URGENT_MS - 1, true));
    CHECK_FALSE(pollAt(backup, 10 * MS_PER_SECOND + URGENT_MS, true)); // waits for an impulse
    CHECK(pollAt(backup, 10 * MS_PER_SECOND + URGENT_MS + IMPULSE_WAIT_MS, true));
    backup.step();
    const CounterBackup again = reloaded();
    CHECK(again.impulses(CHANNEL) == IMPULSES);
    CHECK(again.sinceSend(OTHER_CHANNEL) == 1);
}

TEST_CASE_METHOD(In2TestFixture,
                 "Backup: a bus that is not at rest delays the saving by 1 minute, then the bus is paused", "[counter]")
{
    CounterBackup backup;
    startBackup(backup, region());
    backup.update(CHANNEL, IMPULSES, SINCE_SEND, Cause::Impulse);
    static_cast<void>(pollAt(backup, 1, false));
    const unsigned due = REGULAR_MS;
    CHECK_FALSE(pollAt(backup, due, false));
    CHECK_FALSE(pollAt(backup, due + IMPULSE_WAIT_MS, false)); // the impulse wait is over, the bus is not
    CHECK_FALSE(pollAt(backup, due + BUS_LIMIT_MS - 1, false));
    CHECK(flashOperations() == 0);
    CHECK(pollAt(backup, due + BUS_LIMIT_MS, false));
    backup.step();
    CHECK(reloaded().impulses(CHANNEL) == IMPULSES);
}

TEST_CASE_METHOD(In2TestFixture, "Backup: without a change nothing is written, the same values are no change",
                 "[counter]")
{
    CounterBackup backup;
    startBackup(backup, region());
    backup.update(CHANNEL, 0, 0, Cause::Other); // what it holds already
    for (unsigned now = 0; now <= 3 * REGULAR_MS; now += MS_PER_SECOND)
    {
        REQUIRE_FALSE(pollAt(backup, now, true));
    }
    backup.saveNow();
    CHECK(flashOperations() == 0);

    backup.update(CHANNEL, IMPULSES, SINCE_SEND, Cause::Impulse);
    backup.saveNow();
    CHECK(flashOperations() == 1);
    backup.update(CHANNEL, IMPULSES, SINCE_SEND, Cause::Impulse); // saved already
    backup.saveNow();
    CHECK(flashOperations() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "Backup: the times work over the overflow of millis()", "[counter]")
{
    constexpr unsigned BEFORE_OVERFLOW_MS = 1000;
    const unsigned start = 0u - BEFORE_OVERFLOW_MS; // the time wraps round 1 s later
    CounterBackup backup;
    startBackup(backup, region());
    setMillis(start);
    backup.update(CHANNEL, IMPULSES, SINCE_SEND, Cause::Impulse);
    static_cast<void>(pollAt(backup, start + 1, true));

    CHECK_FALSE(pollAt(backup, start + REGULAR_MS - 1, true));
    CHECK_FALSE(pollAt(backup, start + REGULAR_MS, true));
    CHECK_FALSE(pollAt(backup, start + REGULAR_MS + IMPULSE_WAIT_MS - 1, true));
    CHECK(pollAt(backup, start + REGULAR_MS + IMPULSE_WAIT_MS, true));
    backup.step();
    CHECK(reloaded().impulses(CHANNEL) == IMPULSES);
}

TEST_CASE_METHOD(In2TestFixture,
                 "Backup: the erase and the programming are two steps, a change in between is saved next", "[counter]")
{
    CounterBackup backup;
    startBackup(backup, region());
    constexpr uint32_t PAGES = JOURNAL_SECTORS * PAGES_PER_SECTOR;
    for (uint32_t number = 1; number <= PAGES; number++)
    {
        backup.update(CHANNEL, number, 0, Cause::Other);
        backup.saveNow();
    }
    REQUIRE(iap_calls[I_ERASE] == 0); // the first round needs no erase

    setMillis(0);
    backup.update(CHANNEL, PAGES + 1, 0, Cause::Other);
    static_cast<void>(pollAt(backup, 1, true));
    REQUIRE_FALSE(pollAt(backup, URGENT_MS, true));
    REQUIRE(pollAt(backup, URGENT_MS + IMPULSE_WAIT_MS, true));
    backup.step(); // the erase
    CHECK(iap_calls[I_ERASE] == 1);
    CHECK(iap_calls[I_RAM2FLASH] == static_cast<int>(PAGES));
    CHECK(reloaded().impulses(CHANNEL) == PAGES); // the newest entry is still there

    backup.update(CHANNEL, PAGES + 2, 0, Cause::Impulse); // the program takes the values of the start of the saving
    CHECK_FALSE(pollAt(backup, URGENT_MS + IMPULSE_WAIT_MS + 1, false)); // the second step waits for a quiet bus too
    CHECK(pollAt(backup, URGENT_MS + IMPULSE_WAIT_MS + 2, true));
    backup.step(); // the program
    CHECK(iap_calls[I_RAM2FLASH] == static_cast<int>(PAGES) + 1);
    CHECK(reloaded().impulses(CHANNEL) == PAGES + 1);

    // the change made in between is still to be saved, within 1 minute
    const unsigned saved = URGENT_MS + IMPULSE_WAIT_MS + 2; // the time of the program step
    CHECK_FALSE(pollAt(backup, saved + URGENT_MS - 1, true));
    CHECK_FALSE(pollAt(backup, saved + URGENT_MS, true));
    CHECK(pollAt(backup, saved + URGENT_MS + IMPULSE_WAIT_MS, true));
    backup.step();
    CHECK(reloaded().impulses(CHANNEL) == PAGES + 2);
}

TEST_CASE_METHOD(In2TestFixture, "Backup: the minute of the bus is for the whole saving, later steps do not wait again",
                 "[counter]")
{
    const bool limitOver = GENERATE(false, true);
    CounterBackup backup;
    startBackup(backup, region());
    constexpr uint32_t PAGES = JOURNAL_SECTORS * PAGES_PER_SECTOR;
    for (uint32_t number = 1; number <= PAGES; number++)
    {
        backup.update(CHANNEL, number, 0, Cause::Other);
        backup.saveNow();
    }
    setMillis(0);
    backup.update(CHANNEL, PAGES + 1, 0, Cause::Other);
    static_cast<void>(pollAt(backup, 1, false));
    const unsigned due = URGENT_MS;
    static_cast<void>(pollAt(backup, due, false));
    static_cast<void>(pollAt(backup, due + IMPULSE_WAIT_MS, false));

    // the first step: after the minute for a busy bus, else at once for a quiet one
    unsigned now = due + IMPULSE_WAIT_MS + 1;
    bool busQuiet = true;
    if (limitOver)
    {
        now = due + BUS_LIMIT_MS;
        busQuiet = false;
    }
    REQUIRE(pollAt(backup, now, busQuiet));
    backup.step(); // the erase
    REQUIRE(iap_calls[I_ERASE] == 1);

    // the second step: with a busy bus it follows only if the minute was over before
    CHECK(pollAt(backup, now + 1, false) == limitOver);
    CHECK(pollAt(backup, now + 2, true));
    backup.step(); // the program
    CHECK(reloaded().impulses(CHANNEL) == PAGES + 1);
}

TEST_CASE_METHOD(In2TestFixture, "Backup: a saving that fails is tried again 5 minutes later", "[counter]")
{
    CounterBackup backup;
    startBackup(backup, region());
    backup.update(CHANNEL, IMPULSES, SINCE_SEND, Cause::Other);
    iap_fail_all = true;
    static_cast<void>(pollAt(backup, 1, true));
    REQUIRE_FALSE(pollAt(backup, URGENT_MS, true));
    unsigned now = URGENT_MS + IMPULSE_WAIT_MS;
    unsigned steps = 0;
    while (pollAt(backup, now, true))
    {
        backup.step();
        steps++;
        REQUIRE(steps <= JOURNAL_SECTORS * PAGES_PER_SECTOR + 1); // one round at most, the last step ends it
        now++;
    }
    CHECK(steps > 1);
    CHECK(reloaded().impulses(CHANNEL) == 0);

    iap_fail_all = false;
    CHECK_FALSE(pollAt(backup, now + REGULAR_MS - 1, true));
    CHECK_FALSE(pollAt(backup, now + REGULAR_MS, true));
    CHECK(pollAt(backup, now + REGULAR_MS + IMPULSE_WAIT_MS, true));
    backup.step();
    CHECK(reloaded().impulses(CHANNEL) == IMPULSES);
}

TEST_CASE_METHOD(In2TestFixture, "Backup: a journal that is too small keeps the values in the RAM and asks for nothing",
                 "[counter]")
{
    CounterBackup backup;
    startBackup(backup, {iapAddressOfSector(JOURNAL_FIRST_SECTOR), 1});
    backup.update(CHANNEL, IMPULSES, SINCE_SEND, Cause::Other);
    CHECK_FALSE(pollAt(backup, 10 * REGULAR_MS, true));
    backup.saveNow();
    CHECK(flashOperations() == 0);
    CHECK(backup.impulses(CHANNEL) == IMPULSES);
    CHECK(backup.sinceSend(CHANNEL) == SINCE_SEND);
}
