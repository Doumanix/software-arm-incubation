/*
 *  counter_journal.cpp - The journal of the meter readings in the flash: entries of one flash page, written in turn.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_journal.h"

#include <sblib/internal/iap.h>

#include <cstring>

namespace
{
    constexpr uint32_t ENTRY_IDENTIFICATION = 0x4E52434A; //!< "JCRN"
    constexpr uint16_t FORMAT_VERSION = 1;

    // Octets of an entry
    constexpr uint32_t IDENTIFICATION_OFFSET = 0; //!< 32 bit
    constexpr uint32_t VERSION_OFFSET = 4;        //!< 16 bit
    constexpr uint32_t LENGTH_OFFSET = 6;         //!< 16 bit, the octets of data
    constexpr uint32_t SEQUENCE_OFFSET = 8;       //!< 32 bit, the running number
    constexpr uint32_t DATA_OFFSET = CounterJournal::HEADER_SIZE;
    static_assert(DATA_OFFSET == SEQUENCE_OFFSET + sizeof(uint32_t), "the data follows the running number");

    constexpr uint32_t PAGES_PER_SECTOR = FLASH_SECTOR_SIZE / FLASH_PAGE_SIZE;
    constexpr uint32_t SECTORS_MIN = 2; //!< one sector keeps the newest entry while the next one is erased
    constexpr uint8_t BLANK = 0xFF;     //!< an erased flash octet

    constexpr uint32_t CRC_START = 0xFFFFFFFF;
    constexpr uint32_t CRC_POLYNOMIAL = 0xEDB88320; //!< CRC-32 (IEEE 802.3), the bits in reverse order
    constexpr uint32_t CRC_XOR_OUT = 0xFFFFFFFF;
    constexpr uint8_t CRC_BITS_PER_OCTET = 8;

    template<typename Value>
    Value load(const uint8_t* at)
    {
        Value value;
        memcpy(&value, at, sizeof(value));
        return value;
    }

    template<typename Value>
    void store(uint8_t* at, const Value value)
    {
        memcpy(at, &value, sizeof(value));
    }

    uint32_t crc32(const uint8_t* data, const uint32_t length)
    {
        uint32_t crc = CRC_START;
        for (uint32_t index = 0; index < length; index++)
        {
            crc ^= data[index];
            for (uint8_t bit = 0; bit < CRC_BITS_PER_OCTET; bit++)
            {
                const bool carry = (crc & 1) != 0;
                crc >>= 1;
                if (carry)
                {
                    crc ^= CRC_POLYNOMIAL;
                }
            }
        }
        return crc ^ CRC_XOR_OUT;
    }

    bool isBlank(const uint8_t* data, const uint32_t length)
    {
        for (uint32_t index = 0; index < length; index++)
        {
            if (data[index] != BLANK)
            {
                return false;
            }
        }
        return true;
    }
} // namespace

static_assert(alignof(CounterJournal) >= FLASH_RAM_BUFFER_ALIGNMENT, "the entry is aligned for the programming");

void CounterJournal::begin(const CounterJournalRegion& journalRegion, const uint32_t dataLength)
{
    region = journalRegion;
    dataSize = dataLength;
    found = false;
    newestPage = 0;
    sequence = 0;
    writePage = 0;
    attempts = 0;
    saving = false;
    pageCount = 0;
    const bool fits = (region.start != nullptr) && (region.sectorCount >= SECTORS_MIN) && (dataSize <= DATA_SIZE_MAX);
    if (!fits)
    {
        return;
    }
    pageCount = region.sectorCount * PAGES_PER_SECTOR;

    for (uint32_t page = 0; page < pageCount; page++)
    {
        uint32_t entrySequence = 0;
        if (!entryValid(page, &entrySequence))
        {
            continue;
        }
        // the running number may wrap round: compare as a distance
        if (!found || (static_cast<int32_t>(entrySequence - sequence) > 0))
        {
            found = true;
            newestPage = page;
            sequence = entrySequence;
        }
    }
    if (found)
    {
        writePage = (newestPage + 1) % pageCount;
    }
}

bool CounterJournal::usable() const
{
    return pageCount != 0;
}

bool CounterJournal::read(uint8_t* data) const
{
    if (!found)
    {
        return false;
    }
    memcpy(data, pageAddress(newestPage) + DATA_OFFSET, dataSize);
    return true;
}

void CounterJournal::start(const uint8_t* data)
{
    saving = false;
    if (!usable())
    {
        return;
    }
    memset(entry, BLANK, sizeof(entry));
    store<uint32_t>(entry + IDENTIFICATION_OFFSET, ENTRY_IDENTIFICATION);
    store<uint16_t>(entry + VERSION_OFFSET, FORMAT_VERSION);
    store<uint16_t>(entry + LENGTH_OFFSET, static_cast<uint16_t>(dataSize));
    store<uint32_t>(entry + SEQUENCE_OFFSET, sequence + 1);
    memcpy(entry + DATA_OFFSET, data, dataSize);
    const uint32_t crcOffset = DATA_OFFSET + dataSize;
    store<uint32_t>(entry + crcOffset, crc32(entry, crcOffset));
    attempts = 0;
    saving = true;
}

CounterJournal::Progress CounterJournal::step()
{
    while (saving && (attempts < pageCount))
    {
        uint8_t* target = pageAddress(writePage);
        attempts++;
        if (isBlank(target, FLASH_PAGE_SIZE))
        {
            return program(target);
        }
        if (mayErase(writePage))
        {
            erase(target);
            return Progress::Busy;
        }
        advance(); // a page that is not blank (torn entry, foreign content) inside a sector
    }
    saving = false;
    return Progress::Failed;
}

CounterJournal::Progress CounterJournal::program(uint8_t* target)
{
    const IAP_Status status = iapProgram(target, entry, FLASH_PAGE_SIZE);
    if (status != IAP_SUCCESS)
    {
        advance(); // the page may be half programmed: the next one
        return Progress::Busy;
    }
    found = true;
    newestPage = writePage;
    sequence = load<uint32_t>(entry + SEQUENCE_OFFSET);
    saving = false;
    advance();
    return Progress::Done;
}

void CounterJournal::erase(const uint8_t* target)
{
    const IAP_Status status = iapEraseSector(iapSectorOfAddress(target));
    // The lib checks that the sector is blank: an erase that leaves it dirty is an error and is not repeated
    if (status != IAP_SUCCESS)
    {
        attempts += PAGES_PER_SECTOR - 1; // the pages of the sector count as passed, one round is the most
        skipSector();
    }
}

bool CounterJournal::save(const uint8_t* data)
{
    start(data);
    Progress progress = Progress::Busy;
    while (progress == Progress::Busy)
    {
        progress = step();
    }
    return progress == Progress::Done;
}

uint8_t* CounterJournal::pageAddress(const uint32_t page) const
{
    return region.start + page * FLASH_PAGE_SIZE;
}

bool CounterJournal::entryValid(const uint32_t page, uint32_t* sequenceOfEntry) const
{
    const uint8_t* at = pageAddress(page);
    const uint32_t crcOffset = DATA_OFFSET + dataSize;
    const bool known = (load<uint32_t>(at + IDENTIFICATION_OFFSET) == ENTRY_IDENTIFICATION) &&
                       (load<uint16_t>(at + VERSION_OFFSET) == FORMAT_VERSION) &&
                       (load<uint16_t>(at + LENGTH_OFFSET) == dataSize);
    if (!known || (crc32(at, crcOffset) != load<uint32_t>(at + crcOffset)))
    {
        return false;
    }
    *sequenceOfEntry = load<uint32_t>(at + SEQUENCE_OFFSET);
    return true;
}

bool CounterJournal::mayErase(const uint32_t page) const
{
    const bool startsSector = (page % PAGES_PER_SECTOR) == 0;
    const bool holdsNewest = found && ((newestPage / PAGES_PER_SECTOR) == (page / PAGES_PER_SECTOR));
    return startsSector && !holdsNewest;
}

void CounterJournal::advance()
{
    writePage = (writePage + 1) % pageCount;
}

void CounterJournal::skipSector()
{
    writePage = ((writePage / PAGES_PER_SECTOR + 1) * PAGES_PER_SECTOR) % pageCount;
}
