/*
 *  test_counter_journal.cpp - The journal of the counts in the flash, on the emulated flash with power failures.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_journal.h"
#include "in2_fixture.h"

#include <sblib/internal/iap.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include "iap_emu.h"

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr uint32_t REGION_FIRST_SECTOR = 8; //!< the last sectors of the emulated flash are the user EEPROM
    constexpr uint32_t REGION_SECTORS = 3;
    constexpr uint32_t PAGES_PER_SECTOR = FLASH_SECTOR_SIZE / FLASH_PAGE_SIZE;
    constexpr uint32_t REGION_PAGES = REGION_SECTORS * PAGES_PER_SECTOR;
    constexpr uint32_t DATA_SIZE = 20;
    constexpr uint8_t OUTSIDE_FILL = 0xA5; //!< what the flash outside of the region holds
    constexpr uint8_t FOREIGN_FILL = 0x3C; //!< what another program left in the region
    constexpr uint32_t ROUNDS_SAVES = 2 * REGION_PAGES + REGION_PAGES / 2; //!< two and a half rounds

    // Layout of an entry, as the documentation of the journal says: identification, version, length, running number,
    // data, CRC-32 (IEEE 802.3) over all of it
    constexpr uint32_t VERSION_OFFSET = 4;
    constexpr uint32_t LENGTH_OFFSET = 6;
    constexpr uint32_t SEQUENCE_OFFSET = 8;
    constexpr uint32_t DATA_OFFSET = 12;
    constexpr uint32_t CRC_OFFSET = DATA_OFFSET + DATA_SIZE;
    constexpr uint32_t CRC_START = 0xFFFFFFFF;
    constexpr uint32_t CRC_POLYNOMIAL = 0xEDB88320;
    constexpr uint8_t OCTET_BITS = 8;
    constexpr uint8_t BLANK = 0xFF;          //!< an erased flash octet
    constexpr uint32_t NUMBER_LOW_OCTET = 0; //!< the save number in the first octets of the data
    constexpr uint32_t NUMBER_HIGH_OCTET = 1;

    using Data = std::vector<uint8_t>;

    uint8_t* sectorAddress(const uint32_t sector)
    {
        return FLASH_BASE_ADDRESS + sector * FLASH_SECTOR_SIZE;
    }

    CounterJournalRegion regionOf(const uint32_t firstSector, const uint32_t sectors)
    {
        return {sectorAddress(firstSector), sectors};
    }

    CounterJournalRegion mainRegion()
    {
        return regionOf(REGION_FIRST_SECTOR, REGION_SECTORS);
    }

    uint8_t* pageAddress(const uint32_t page)
    {
        return mainRegion().start + page * FLASH_PAGE_SIZE;
    }

    /// The data of the save number @p number: it names the number, so a mix-up shows
    Data dataOf(const uint32_t number)
    {
        Data data(DATA_SIZE);
        for (uint32_t index = 0; index < DATA_SIZE; index++)
        {
            data[index] = static_cast<uint8_t>(number + index);
        }
        data[NUMBER_LOW_OCTET] = static_cast<uint8_t>(number);
        data[NUMBER_HIGH_OCTET] = static_cast<uint8_t>(number >> OCTET_BITS);
        return data;
    }

    uint32_t referenceCrc(const uint8_t* data, const uint32_t length)
    {
        uint32_t crc = CRC_START;
        for (uint32_t index = 0; index < length; index++)
        {
            crc ^= data[index];
            for (uint8_t bit = 0; bit < OCTET_BITS; bit++)
            {
                const bool carry = (crc & 1) != 0;
                crc >>= 1;
                if (carry)
                {
                    crc ^= CRC_POLYNOMIAL;
                }
            }
        }
        return ~crc;
    }

    /// Writes the CRC of the entry in the page at @p page again, after a test changed the entry
    void fixCrc(const uint32_t page)
    {
        const uint32_t crc = referenceCrc(pageAddress(page), CRC_OFFSET);
        for (uint32_t index = 0; index < sizeof(crc); index++)
        {
            pageAddress(page)[CRC_OFFSET + index] = static_cast<uint8_t>(crc >> (index * OCTET_BITS));
        }
    }

    /// Gives the entry in the page at @p page another running number and writes its CRC again
    void setSequence(const uint32_t page, const uint32_t number)
    {
        for (uint32_t index = 0; index < sizeof(number); index++)
        {
            pageAddress(page)[SEQUENCE_OFFSET + index] = static_cast<uint8_t>(number >> (index * OCTET_BITS));
        }
        fixCrc(page);
    }

    uint32_t sequenceOfPage(const uint32_t page)
    {
        uint32_t number = 0;
        std::memcpy(&number, pageAddress(page) + SEQUENCE_OFFSET, sizeof(number));
        return number;
    }

    /// Blank flash, a fill outside of the region that must never change, no pending error or power cut
    void prepareFlash()
    {
        IAP_Init_Flash(BLANK);
        std::memset(FLASH_BASE_ADDRESS, OUTSIDE_FILL, FLASH_SIZE);
        std::memset(mainRegion().start, BLANK, REGION_SECTORS * FLASH_SECTOR_SIZE);
        std::memset(iap_calls, 0, sizeof(iap_calls));
        iap_program_log_count = 0;
        iap_fail_countdown = 0;
        iap_fail_all = false;
    }

    bool outsideUnchanged()
    {
        const uint8_t* flash = FLASH_BASE_ADDRESS;
        const uint32_t regionStart = REGION_FIRST_SECTOR * FLASH_SECTOR_SIZE;
        const uint32_t regionEnd = regionStart + REGION_SECTORS * FLASH_SECTOR_SIZE;
        return std::all_of(flash, flash + regionStart, [](const uint8_t octet) { return octet == OUTSIDE_FILL; }) &&
               std::all_of(flash + regionEnd, flash + FLASH_SIZE,
                           [](const uint8_t octet) { return octet == OUTSIDE_FILL; });
    }

    Data newestData(const CounterJournalRegion& region, bool& found)
    {
        CounterJournal journal;
        journal.begin(region, DATA_SIZE);
        Data data(DATA_SIZE);
        found = journal.read(data.data());
        return data;
    }

    /// The page the entry of the save number @p number is in, -1 if none is
    int pageOfEntry(const Data& data)
    {
        for (uint32_t page = 0; page < REGION_PAGES; page++)
        {
            if (std::memcmp(pageAddress(page) + DATA_OFFSET, data.data(), DATA_SIZE) == 0)
            {
                return static_cast<int>(page);
            }
        }
        return -1;
    }

    uint32_t eraseCountOfSector(const uint32_t sector)
    {
        return IAP_Emu_GetEraseCount(sector * PAGES_PER_SECTOR);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Journal: an empty region has no entry, the first entry goes to the first page",
                 "[counter]")
{
    prepareFlash();
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    Data data(DATA_SIZE);
    CHECK(journal.usable());
    CHECK_FALSE(journal.read(data.data()));

    REQUIRE(journal.save(dataOf(1).data()));
    CHECK(iap_calls[I_ERASE] == 0); // the sector is blank
    CHECK(iap_calls[I_RAM2FLASH] == 1);
    CHECK(pageOfEntry(dataOf(1)) == 0);
    bool found = false;
    CHECK(newestData(mainRegion(), found) == dataOf(1));
    CHECK(found);
    CHECK(outsideUnchanged());
}

TEST_CASE_METHOD(In2TestFixture, "Journal: the newest entry is found again and the next one goes behind it",
                 "[counter]")
{
    prepareFlash();
    constexpr uint32_t ENTRIES = 5;
    CounterJournal first;
    first.begin(mainRegion(), DATA_SIZE);
    for (uint32_t number = 1; number <= ENTRIES; number++)
    {
        REQUIRE(first.save(dataOf(number).data()));
    }

    CounterJournal second;
    second.begin(mainRegion(), DATA_SIZE);
    Data data(DATA_SIZE);
    REQUIRE(second.read(data.data()));
    CHECK(data == dataOf(ENTRIES));
    REQUIRE(second.save(dataOf(ENTRIES + 1).data()));
    CHECK(pageOfEntry(dataOf(ENTRIES + 1)) == static_cast<int>(ENTRIES));
    CHECK(outsideUnchanged());
}

TEST_CASE_METHOD(In2TestFixture, "Journal: foreign content is passed over, only the first sector is erased",
                 "[counter]")
{
    prepareFlash();
    std::memset(mainRegion().start, FOREIGN_FILL, REGION_SECTORS * FLASH_SECTOR_SIZE);
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    Data data(DATA_SIZE);
    CHECK_FALSE(journal.read(data.data()));

    REQUIRE(journal.save(dataOf(1).data()));
    CHECK(iap_calls[I_ERASE] == 1);
    CHECK(pageOfEntry(dataOf(1)) == 0);
    bool found = false;
    CHECK(newestData(mainRegion(), found) == dataOf(1));
    CHECK(found);
    // the other sectors still hold what the other program left
    CHECK(*pageAddress(PAGES_PER_SECTOR) == FOREIGN_FILL);
    CHECK(pageAddress(REGION_PAGES - 1)[FLASH_PAGE_SIZE - 1] == FOREIGN_FILL);
    CHECK(outsideUnchanged());
}

TEST_CASE_METHOD(In2TestFixture, "Journal: over more than two rounds every save reads back and erases stay rare",
                 "[counter]")
{
    prepareFlash();
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    for (uint32_t number = 1; number <= ROUNDS_SAVES; number++)
    {
        REQUIRE(journal.save(dataOf(number).data()));
        bool found = false;
        REQUIRE(newestData(mainRegion(), found) == dataOf(number));
        REQUIRE(found);
    }
    // the first round uses blank sectors; from then on a sector is erased when the next round needs it
    const uint32_t erases = static_cast<uint32_t>(iap_calls[I_ERASE]);
    CHECK(erases == (ROUNDS_SAVES - 1) / PAGES_PER_SECTOR - (REGION_SECTORS - 1));
    CHECK(static_cast<uint32_t>(iap_calls[I_RAM2FLASH]) == ROUNDS_SAVES);
    for (uint32_t sector = 0; sector < REGION_SECTORS; sector++)
    {
        CHECK(eraseCountOfSector(REGION_FIRST_SECTOR + sector) <= erases / REGION_SECTORS + 1);
    }
    CHECK(outsideUnchanged());
}

TEST_CASE_METHOD(In2TestFixture, "Journal: at the sector limit the erase is one step, the program the next",
                 "[counter]")
{
    prepareFlash();
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    for (uint32_t number = 1; number <= REGION_PAGES; number++)
    {
        REQUIRE(journal.save(dataOf(number).data()));
    }
    // the next entry goes to the first page again: its sector holds old entries and is erased, the newest entry is in
    // the last sector
    journal.start(dataOf(REGION_PAGES + 1).data());
    CHECK(journal.step() == CounterJournal::Progress::Busy);
    CHECK(iap_calls[I_ERASE] == 1);
    CHECK(*pageAddress(0) == BLANK);
    bool found = false;
    CHECK(newestData(mainRegion(), found) == dataOf(REGION_PAGES)); // a power failure here loses nothing
    CHECK(found);

    CHECK(journal.step() == CounterJournal::Progress::Done);
    CHECK(pageOfEntry(dataOf(REGION_PAGES + 1)) == 0);
    CHECK(newestData(mainRegion(), found) == dataOf(REGION_PAGES + 1));
}

TEST_CASE_METHOD(In2TestFixture, "Journal: a newest entry with a wrong CRC is ignored, the one before is used",
                 "[counter]")
{
    prepareFlash();
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    for (uint32_t number = 1; number <= 3; number++)
    {
        REQUIRE(journal.save(dataOf(number).data()));
    }
    pageAddress(2)[DATA_OFFSET + 1] ^= 1; // a bit of the data of the entry 3

    bool found = false;
    CHECK(newestData(mainRegion(), found) == dataOf(2));
    CHECK(found);
    // the damaged page is passed over, not programmed again
    CounterJournal after;
    after.begin(mainRegion(), DATA_SIZE);
    REQUIRE(after.save(dataOf(4).data()));
    CHECK(pageOfEntry(dataOf(4)) == 3);
}

TEST_CASE_METHOD(In2TestFixture, "Journal: an entry of another version or length is foreign", "[counter]")
{
    prepareFlash();
    const bool otherVersion = GENERATE(false, true);
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    REQUIRE(journal.save(dataOf(1).data()));
    REQUIRE(journal.save(dataOf(2).data()));
    // the entry 2 is valid in its own way, but of another format: the CRC fits
    if (otherVersion)
    {
        pageAddress(1)[VERSION_OFFSET] = 2;
    }
    else
    {
        pageAddress(1)[LENGTH_OFFSET] = DATA_SIZE - 1;
    }
    fixCrc(1);

    bool found = false;
    CHECK(newestData(mainRegion(), found) == dataOf(1));
    CHECK(found);
}

TEST_CASE_METHOD(In2TestFixture, "Journal: a region of less than two sectors keeps nothing and changes nothing",
                 "[counter]")
{
    prepareFlash();
    const uint32_t sectors = GENERATE(0u, 1u);
    CounterJournal journal;
    journal.begin(regionOf(REGION_FIRST_SECTOR, sectors), DATA_SIZE);
    Data data(DATA_SIZE);
    CHECK_FALSE(journal.usable());
    CHECK_FALSE(journal.read(data.data()));
    CHECK_FALSE(journal.save(dataOf(1).data()));
    CHECK(iap_calls[I_ERASE] == 0);
    CHECK(iap_calls[I_RAM2FLASH] == 0);
    CHECK(std::all_of(mainRegion().start, mainRegion().start + REGION_SECTORS * FLASH_SECTOR_SIZE,
                      [](const uint8_t octet) { return octet == BLANK; }));
    CHECK(outsideUnchanged());
}

TEST_CASE_METHOD(In2TestFixture, "Journal: a failed program goes on at the next page", "[counter]")
{
    prepareFlash();
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    iap_fail_countdown = 1; // the first program call fails
    REQUIRE(journal.save(dataOf(1).data()));
    CHECK(iap_calls[I_RAM2FLASH] == 2);
    CHECK(pageOfEntry(dataOf(1)) == 1);
    bool found = false;
    CHECK(newestData(mainRegion(), found) == dataOf(1));
    CHECK(found);
    CHECK(outsideUnchanged());
}

TEST_CASE_METHOD(In2TestFixture, "Journal: a failed erase goes on at the next sector", "[counter]")
{
    prepareFlash();
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    for (uint32_t number = 1; number <= REGION_PAGES; number++)
    {
        REQUIRE(journal.save(dataOf(number).data()));
    }
    iap_calls[I_ERASE] = 0;
    iap_fail_countdown = 1; // the erase of the first sector fails
    REQUIRE(journal.save(dataOf(REGION_PAGES + 1).data()));
    CHECK(iap_calls[I_ERASE] == 2);
    CHECK(pageOfEntry(dataOf(REGION_PAGES + 1)) == static_cast<int>(PAGES_PER_SECTOR));
    bool found = false;
    CHECK(newestData(mainRegion(), found) == dataOf(REGION_PAGES + 1));
    CHECK(found);
    CHECK(outsideUnchanged());
}

TEST_CASE_METHOD(In2TestFixture, "Journal: the sector of the newest entry is never erased, also after failed erases",
                 "[counter]")
{
    prepareFlash();
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    for (uint32_t number = 1; number <= REGION_PAGES; number++)
    {
        REQUIRE(journal.save(dataOf(number).data()));
    }
    bool found = false;
    journal.start(dataOf(REGION_PAGES + 1).data());

    // the erases of the first and the second sector fail, the pointer comes round to the sector of the newest entry
    iap_fail_all = true;
    CHECK(journal.step() == CounterJournal::Progress::Busy);
    CHECK(journal.step() == CounterJournal::Progress::Busy);
    iap_fail_all = false;
    CounterJournal::Progress progress = CounterJournal::Progress::Busy;
    while (progress == CounterJournal::Progress::Busy)
    {
        progress = journal.step();
        if (progress == CounterJournal::Progress::Busy)
        {
            REQUIRE(newestData(mainRegion(), found) == dataOf(REGION_PAGES));
        }
    }
    // the two failed erases pass 32 pages, the sector of the newest entry the last 16: that is the round, no entry
    CHECK(progress == CounterJournal::Progress::Failed);
    CHECK(newestData(mainRegion(), found) == dataOf(REGION_PAGES));
    CHECK(found);
    CHECK(outsideUnchanged());
}

TEST_CASE_METHOD(In2TestFixture, "Journal: a flash that fails always ends one saving after one round", "[counter]")
{
    prepareFlash();
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    for (uint32_t number = 1; number <= REGION_PAGES; number++)
    {
        REQUIRE(journal.save(dataOf(number).data()));
    }
    iap_fail_all = true;
    iap_calls[I_RAM2FLASH] = 0;
    iap_calls[I_ERASE] = 0;
    CHECK_FALSE(journal.save(dataOf(REGION_PAGES + 1).data()));
    CHECK(static_cast<uint32_t>(iap_calls[I_RAM2FLASH] + iap_calls[I_ERASE]) <= REGION_PAGES);
    CHECK(static_cast<uint32_t>(iap_calls[I_ERASE]) <= REGION_SECTORS); // a failed erase passes its sector

    iap_fail_all = false;
    REQUIRE(journal.save(dataOf(REGION_PAGES + 2).data())); // the next time it works
    bool found = false;
    CHECK(newestData(mainRegion(), found) == dataOf(REGION_PAGES + 2));
    CHECK(found);
    CHECK(outsideUnchanged());
}

TEST_CASE_METHOD(In2TestFixture, "Journal: an erase that does not clear the sector is not repeated", "[counter]")
{
    prepareFlash();
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    for (uint32_t number = 1; number <= REGION_PAGES; number++)
    {
        REQUIRE(journal.save(dataOf(number).data()));
    }
    iap_calls[I_ERASE] = 0;
    // the erase does nothing, the blank check of the lib reports it (the RP2350 lib does the same)
    IAP_Emu_PowerCutAfter(1, IAP_EMU_CUT_DROP);
    CHECK_FALSE(journal.save(dataOf(REGION_PAGES + 1).data()));
    CHECK(static_cast<uint32_t>(iap_calls[I_ERASE]) <= REGION_SECTORS);
    CHECK(IAP_Emu_PowerCutOccurred());
}

TEST_CASE_METHOD(In2TestFixture, "Journal: the running number wraps round, the entry behind 0xFFFFFFFF is the newest",
                 "[counter]")
{
    constexpr uint32_t BEFORE_WRAP = 0xFFFFFFFE;
    constexpr uint32_t LAST = 0xFFFFFFFF;
    constexpr uint32_t AFTER_WRAP = 0;
    prepareFlash();
    CounterJournal journal;
    journal.begin(mainRegion(), DATA_SIZE);
    for (uint32_t number = 1; number <= 3; number++)
    {
        REQUIRE(journal.save(dataOf(number).data()));
    }
    // the three entries get the running numbers around the wrap, the CRC fits again
    setSequence(0, BEFORE_WRAP);
    setSequence(1, LAST);
    setSequence(2, AFTER_WRAP);

    bool found = false;
    CHECK(newestData(mainRegion(), found) == dataOf(3));
    CHECK(found);
    CounterJournal restarted;
    restarted.begin(mainRegion(), DATA_SIZE);
    REQUIRE(restarted.save(dataOf(4).data()));
    CHECK(pageOfEntry(dataOf(4)) == 3); // behind the newest entry
    CHECK(newestData(mainRegion(), found) == dataOf(4));
    CHECK(sequenceOfPage(3) == AFTER_WRAP + 1);
}

TEST_CASE_METHOD(In2TestFixture,
                 "Journal: after a power failure at any flash operation the new or the old entry is read", "[counter]")
{
    const IAP_Emu_CutMode mode = GENERATE(IAP_EMU_CUT_DROP, IAP_EMU_CUT_HALF, IAP_EMU_CUT_PATTERN);

    // one run without a cut counts the flash operations of all saves
    prepareFlash();
    CounterJournal counting;
    counting.begin(mainRegion(), DATA_SIZE);
    for (uint32_t number = 1; number <= ROUNDS_SAVES; number++)
    {
        REQUIRE(counting.save(dataOf(number).data()));
    }
    const unsigned operations = static_cast<unsigned>(iap_calls[I_ERASE] + iap_calls[I_RAM2FLASH]);
    REQUIRE(operations > ROUNDS_SAVES);

    for (unsigned cutAt = 1; cutAt <= operations; cutAt++)
    {
        prepareFlash();
        CounterJournal journal;
        journal.begin(mainRegion(), DATA_SIZE);
        IAP_Emu_PowerCutAfter(cutAt, mode);
        uint32_t inProgress = 0;
        while (!IAP_Emu_PowerCutOccurred())
        {
            inProgress++;
            REQUIRE(inProgress <= ROUNDS_SAVES);
            static_cast<void>(journal.save(dataOf(inProgress).data()));
        }

        IAP_Emu_PowerOn();
        bool found = false;
        const Data read = newestData(mainRegion(), found);
        if (inProgress == 1)
        {
            REQUIRE((!found || (read == dataOf(1))));
        }
        else
        {
            REQUIRE(found);
            REQUIRE((read == dataOf(inProgress) || read == dataOf(inProgress - 1)));
        }
        REQUIRE(outsideUnchanged());

        // the device goes on with what it finds
        CounterJournal restarted;
        restarted.begin(mainRegion(), DATA_SIZE);
        REQUIRE(restarted.save(dataOf(inProgress + 1).data()));
        REQUIRE(newestData(mainRegion(), found) == dataOf(inProgress + 1));
        REQUIRE(outsideUnchanged());
    }
}
