/*
 *  test_counter_persistence.cpp - The function "Counting": the counts over a power failure, a restart and a download.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_support.h"
#include "in2_device.h"
#include "in2_fixture.h"

#include "iap_emu.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr unsigned MS_PER_SECOND = 1000;
    constexpr unsigned SECONDS_PER_MINUTE = 60;
    constexpr unsigned MS_PER_MINUTE = SECONDS_PER_MINUTE * MS_PER_SECOND;
    constexpr unsigned SECOND_STEP_MS = MS_PER_SECOND; //!< the application runs once a second while time passes
    constexpr unsigned REGULAR_MINUTES = 5;            //!< the first change is saved after 5 minutes
    constexpr unsigned IMPULSE_WAIT_SECONDS = 10;      //!< and the wait for an impulse of 10 s
    constexpr unsigned MARGIN_SECONDS = 2;
    constexpr unsigned REGULAR_MS = REGULAR_MINUTES * MS_PER_MINUTE;
    constexpr unsigned IMPULSE_WAIT_MS = IMPULSE_WAIT_SECONDS * MS_PER_SECOND;
    constexpr unsigned MARGIN_MS = MARGIN_SECONDS * MS_PER_SECOND;
    constexpr unsigned SAVED_AFTER_MS = REGULAR_MS + IMPULSE_WAIT_MS + MARGIN_MS;
    /// A reset or a setting by the bus is saved after 1 minute and the wait of 10 s
    constexpr unsigned BUS_SAVED_AFTER_MS = MS_PER_MINUTE + IMPULSE_WAIT_MS + MARGIN_MS;
    constexpr unsigned BEFORE_BUS_SAVED_MS = MS_PER_MINUTE - MARGIN_MS;
    constexpr unsigned BEFORE_SAVED_MS = REGULAR_MS - MS_PER_MINUTE;
    constexpr uint16_t NEVER = 1000; //!< N that the tests do not reach
    constexpr uint8_t CHANNEL = 0;
    constexpr uint8_t OTHER_CHANNEL = 1;
    constexpr unsigned RESET = 1;
    constexpr unsigned UNITS_PER_IMPULSE_PAIR = 2;
    constexpr uint8_t NEW_DEBOUNCE_MS = 5; //!< what a partial download changes that has no effect on the count
    constexpr uint32_t FLASH_PAGES_PER_SECTOR = FLASH_SECTOR_SIZE / FLASH_PAGE_SIZE;
    constexpr uint32_t LOW_OCTET_OF_WORD = 1;
    constexpr uint32_t LOW_OCTET_OF_LONG = 3;

    using Octets = std::vector<uint8_t>;
    using Telegrams = std::vector<Octets>;

    CounterSetup meterSetup(const uint16_t sendEvery)
    {
        CounterSetup setup;
        setup.type = CounterType::FOUR_OCTETS_UNSIGNED;
        setup.sendEvery = sendEvery;
        return setup;
    }

    Octets meter(const uint32_t value)
    {
        return {static_cast<uint8_t>(value >> 24), static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 8),
                static_cast<uint8_t>(value)};
    }

    /// A device whose channel 0 is a meter reading of 4 octets, running
    void startMeter(In2Device& device, const uint16_t sendEvery = NEVER)
    {
        ParameterImage image;
        setCounter(image, CHANNEL, meterSetup(sendEvery));
        startCounterDevice(device, image, counterObjects(BYTE_4));
    }

    void downloadMeter(In2Device& device, const CounterSetup& setup, const uint8_t objectType)
    {
        ParameterImage image;
        setCounter(image, CHANNEL, setup);
        device.download(image, counterObjects(objectType));
    }

    constexpr unsigned JOURNAL_FIRST_SECTOR = 8; //!< the sectors of the journal on the emulated flash
    constexpr unsigned JOURNAL_SECTORS = 3;

    /// Number of pages the counter journal has programmed since the flash was made blank
    unsigned journalPrograms()
    {
        const unsigned first = JOURNAL_FIRST_SECTOR * FLASH_SECTOR_SIZE;
        const unsigned end = first + JOURNAL_SECTORS * FLASH_SECTOR_SIZE;
        unsigned count = 0;
        for (unsigned index = 0; index < iap_program_log_count; index++)
        {
            if ((iap_program_log[index] >= first) && (iap_program_log[index] < end))
            {
                count++;
            }
        }
        return count;
    }

    /// Number of erases of pages of the counter journal
    unsigned journalErases()
    {
        unsigned count = 0;
        for (unsigned page = JOURNAL_FIRST_SECTOR * FLASH_PAGES_PER_SECTOR;
             page < (JOURNAL_FIRST_SECTOR + JOURNAL_SECTORS) * FLASH_PAGES_PER_SECTOR; page++)
        {
            count += IAP_Emu_GetEraseCount(page);
        }
        return count;
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "A count is kept over a power failure once it is saved, nothing is sent", "[counter]")
{
    constexpr unsigned IMPULSES = 7;
    In2Device device;
    startMeter(device);
    sendImpulses(device, CHANNEL, IMPULSES);
    device.advance(SAVED_AFTER_MS, SECOND_STEP_MS);

    device.clearSent();
    device.restart();
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).empty());
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES));
    sendImpulses(device, CHANNEL, 1);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES + 1));
}

TEST_CASE_METHOD(In2TestFixture, "A power failure before the time gives the last saved count", "[counter]")
{
    constexpr unsigned FIRST = 3;
    constexpr unsigned SECOND = 4;
    In2Device device;
    startMeter(device);
    sendImpulses(device, CHANNEL, FIRST);
    device.advance(SAVED_AFTER_MS, SECOND_STEP_MS);
    sendImpulses(device, CHANNEL, SECOND);
    device.advance(BEFORE_SAVED_MS, SECOND_STEP_MS);

    device.restart();
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(FIRST));
}

TEST_CASE_METHOD(In2TestFixture, "A restart of the firmware saves at once, also after a download", "[counter]")
{
    constexpr unsigned IMPULSES = 5;
    const bool download = GENERATE(false, true);
    In2Device device;
    startMeter(device);
    sendImpulses(device, CHANNEL, IMPULSES);
    if (download)
    {
        downloadCounterOctet(device, CHANNEL, CounterOffset::DEBOUNCE_TIME, NEW_DEBOUNCE_MS);
    }
    const unsigned before = journalPrograms();

    device.restartFirmware();
    CHECK(journalPrograms() == before + 1);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES));
}

TEST_CASE_METHOD(In2TestFixture, "A restart without a change writes nothing into the flash", "[counter]")
{
    In2Device device;
    startMeter(device);
    device.advance(SAVED_AFTER_MS, SECOND_STEP_MS);
    device.restartFirmware();
    device.advance(SAVED_AFTER_MS, SECOND_STEP_MS);
    device.restartFirmware();
    CHECK(journalPrograms() == 0);
    CHECK(journalErases() == 0);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(0));
}

TEST_CASE_METHOD(In2TestFixture, "A download without a restart keeps the count, nothing is sent", "[counter]")
{
    constexpr unsigned IMPULSES = 5;
    In2Device device;
    startMeter(device);
    sendImpulses(device, CHANNEL, IMPULSES);

    device.clearSent();
    downloadCounterOctet(device, CHANNEL, CounterOffset::DEBOUNCE_TIME, NEW_DEBOUNCE_MS);
    device.advance(SECOND_STEP_MS, 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).empty());
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES));
}

TEST_CASE_METHOD(In2TestFixture, "A download that changes the units, the multiplier or the type converts the count",
                 "[counter]")
{
    enum class Change : uint8_t
    {
        Multiplier,
        Pulses,
        Type
    };
    constexpr unsigned IMPULSES = 10;
    constexpr uint8_t NEW_MULTIPLIER = 3;
    const Change change = GENERATE(Change::Multiplier, Change::Pulses, Change::Type);
    In2Device device;
    startMeter(device);
    sendImpulses(device, CHANNEL, IMPULSES);

    Octets expected = meter(IMPULSES);
    if (change == Change::Multiplier)
    {
        downloadCounterOctet(device, CHANNEL, CounterOffset::MULTIPLIER + LOW_OCTET_OF_WORD, NEW_MULTIPLIER);
        expected = meter(IMPULSES * NEW_MULTIPLIER);
    }
    if (change == Change::Pulses)
    {
        downloadCounterOctet(device, CHANNEL, CounterOffset::PULSES + LOW_OCTET_OF_LONG, UNITS_PER_IMPULSE_PAIR);
        expected = meter(IMPULSES / UNITS_PER_IMPULSE_PAIR);
    }
    if (change == Change::Type)
    {
        // the object of another size needs the tables of a full download, which goes on from the saved count
        device.restartFirmware();
        CounterSetup setup = meterSetup(NEVER);
        setup.type = CounterType::TWO_OCTETS_UNSIGNED;
        downloadMeter(device, setup, BYTE_2);
        expected = {0, static_cast<uint8_t>(IMPULSES)};
    }
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == expected);
}

TEST_CASE_METHOD(In2TestFixture, "A download with N not above the impulses since the last sending begins again at 0",
                 "[counter]")
{
    constexpr uint16_t OLD_EVERY = 10;
    constexpr uint16_t NEW_EVERY = 5;
    constexpr unsigned IMPULSES = 7;
    In2Device device;
    startMeter(device, OLD_EVERY);
    sendImpulses(device, CHANNEL, IMPULSES);
    REQUIRE(counterWrites(device, CHANNEL, OBJECT_COUNTER).empty());

    downloadCounterOctet(device, CHANNEL, CounterOffset::SEND_EVERY + LOW_OCTET_OF_WORD, NEW_EVERY);
    sendImpulses(device, CHANNEL, NEW_EVERY - 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).empty());
    sendImpulses(device, CHANNEL, 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{meter(IMPULSES + NEW_EVERY)});
}

TEST_CASE_METHOD(In2TestFixture, "The progress to the next sending is kept over a restart", "[counter]")
{
    constexpr uint16_t EVERY = 5;
    constexpr unsigned BEFORE = 3;
    In2Device device;
    startMeter(device, EVERY);
    sendImpulses(device, CHANNEL, BEFORE);
    device.restartFirmware();

    sendImpulses(device, CHANNEL, EVERY - BEFORE - 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).empty());
    sendImpulses(device, CHANNEL, 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER) == Telegrams{meter(EVERY)});
}

TEST_CASE_METHOD(In2TestFixture, "Resetting or setting by the bus is saved after 1 minute", "[counter]")
{
    constexpr unsigned IMPULSES = 5;
    constexpr uint32_t SET_VALUE = 42;
    const bool reset = GENERATE(false, true);
    const bool failureAfter = GENERATE(false, true);
    In2Device device;
    startMeter(device);
    sendImpulses(device, CHANNEL, IMPULSES);
    device.advance(SAVED_AFTER_MS, SECOND_STEP_MS); // the count is saved

    uint32_t newValue = SET_VALUE;
    if (reset)
    {
        newValue = 0;
        writeCounterObject(device, CHANNEL, OBJECT_RESET, RESET);
    }
    else
    {
        writeCounterData(device, CHANNEL, OBJECT_COUNTER, meter(SET_VALUE));
    }
    if (failureAfter)
    {
        device.advance(BUS_SAVED_AFTER_MS, SECOND_STEP_MS);
    }
    else
    {
        device.advance(BEFORE_BUS_SAVED_MS, SECOND_STEP_MS);
    }

    device.restart();
    if (failureAfter)
    {
        CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(newValue));
    }
    else
    {
        CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES));
    }
}

TEST_CASE_METHOD(In2TestFixture, "Two channels keep different counts", "[counter]")
{
    constexpr unsigned FIRST_IMPULSES = 3;
    constexpr unsigned SECOND_IMPULSES = 9;
    ParameterImage image;
    setCounter(image, CHANNEL, meterSetup(NEVER));
    setCounter(image, OTHER_CHANNEL, meterSetup(NEVER));
    In2Device device;
    startCounterDevice(device, image, counterObjects(BYTE_4));
    sendImpulses(device, CHANNEL, FIRST_IMPULSES);
    sendImpulses(device, OTHER_CHANNEL, SECOND_IMPULSES);
    device.restartFirmware();

    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(FIRST_IMPULSES));
    CHECK(readCounterObject(device, OTHER_CHANNEL, OBJECT_COUNTER) == meter(SECOND_IMPULSES));
}

TEST_CASE_METHOD(In2TestFixture, "A channel that does not count for a while goes on where it stopped", "[counter]")
{
    constexpr unsigned IMPULSES = 5;
    In2Device device;
    startMeter(device);
    sendImpulses(device, CHANNEL, IMPULSES);

    device.restartFirmware(); // the full downloads of the host start the device again from the flash
    ParameterImage withoutFunction;
    device.download(withoutFunction, counterObjects(BYTE_4));
    sendImpulses(device, CHANNEL, 1); // another function: no counting

    downloadMeter(device, meterSetup(NEVER), BYTE_4);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES));
    sendImpulses(device, CHANNEL, 1);
    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES + 1));
}

TEST_CASE_METHOD(In2TestFixture, "The 1 bit counter keeps its state over a restart", "[counter]")
{
    constexpr uint16_t THRESHOLD = 2;
    constexpr unsigned IMPULSES = 3;
    CounterSetup setup;
    setup.divisor = THRESHOLD;
    setup.sendEvery = NEVER;
    ParameterImage image;
    setCounter(image, CHANNEL, setup);
    In2Device device;
    startCounterDevice(device, image, counterObjects(BIT_1));
    sendImpulses(device, CHANNEL, IMPULSES);
    REQUIRE(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == Octets{1});
    device.restartFirmware();

    CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == Octets{1});
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).empty());
}

TEST_CASE_METHOD(In2TestFixture, "Every flash step of the saving pauses the bus, which runs again afterwards",
                 "[counter]")
{
    constexpr unsigned IMPULSES = 6;
    const bool fullJournal = GENERATE(false, true);
    In2Device device;
    startMeter(device, IMPULSES + 1);
    if (fullJournal)
    {
        // every entry of the journal is used: the next saving erases a sector first and programs in a second step
        for (unsigned entry = 0; entry < JOURNAL_SECTORS * FLASH_PAGES_PER_SECTOR; entry++)
        {
            sendImpulses(device, CHANNEL, 1);
            device.restartFirmware();
        }
        REQUIRE(journalErases() == 0);
    }
    sendImpulses(device, CHANNEL, IMPULSES);

    // a resumed bus is not at rest in the pass that follows; the quiet bus is the rule in every other pass
    unsigned passesWithResumedBus = 0;
    for (unsigned passed = 0; passed < SAVED_AFTER_MS; passed += SECOND_STEP_MS)
    {
        device.advance(SECOND_STEP_MS, SECOND_STEP_MS);
        if (!device.busIdle())
        {
            passesWithResumedBus++;
        }
    }
    unsigned steps = 1;
    if (fullJournal)
    {
        steps = 2;                                        // the erase and the programming
        CHECK(journalErases() == FLASH_PAGES_PER_SECTOR); // the pages of one sector
    }
    CHECK(passesWithResumedBus == steps);

    // the bus works again: one more round of N impulses sends once
    device.clearSent();
    sendImpulses(device, CHANNEL, IMPULSES + 1);
    CHECK(counterWrites(device, CHANNEL, OBJECT_COUNTER).size() == 1);
}

TEST_CASE_METHOD(In2TestFixture, "A bus that is never at rest delays the saving by 1 minute at most", "[counter]")
{
    constexpr unsigned IMPULSES = 6;
    constexpr unsigned SAVED_AFTER_BUS_MS = REGULAR_MS + MS_PER_MINUTE + MARGIN_MS;
    constexpr unsigned BEFORE_BUS_LIMIT_MS = REGULAR_MS + MS_PER_MINUTE - MARGIN_MS;
    const bool failureAfterLimit = GENERATE(false, true);
    In2Device device;
    startMeter(device);
    sendImpulses(device, CHANNEL, IMPULSES);
    device.pauseBus(); // a paused bus is not at rest

    if (failureAfterLimit)
    {
        device.advance(SAVED_AFTER_BUS_MS, SECOND_STEP_MS);
    }
    else
    {
        device.advance(BEFORE_BUS_LIMIT_MS, SECOND_STEP_MS);
    }
    device.restart();
    if (failureAfterLimit)
    {
        CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES));
    }
    else
    {
        CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(0));
    }
}

TEST_CASE_METHOD(In2TestFixture, "An open connection holds back the saving that is due", "[counter]")
{
    constexpr unsigned IMPULSES = 6;
    constexpr unsigned BEFORE_END_OF_WAIT_MS = REGULAR_MS + IMPULSE_WAIT_MS - MS_PER_SECOND;
    constexpr unsigned AFTER_END_OF_WAIT_MS = MARGIN_MS;
    const bool connected = GENERATE(false, true);
    In2Device device;
    startMeter(device);
    sendImpulses(device, CHANNEL, IMPULSES);
    device.advance(BEFORE_END_OF_WAIT_MS, SECOND_STEP_MS);
    if (connected)
    {
        device.openConnection(); // it ends after 6 s without a telegram: the saving would be due before that
    }
    device.advance(AFTER_END_OF_WAIT_MS, SECOND_STEP_MS);

    device.restart();
    if (connected)
    {
        CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(0));
    }
    else
    {
        CHECK(readCounterObject(device, CHANNEL, OBJECT_COUNTER) == meter(IMPULSES));
    }
}
