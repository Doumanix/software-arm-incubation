/*
 *  counter_journal.h - The journal of the meter readings in the flash: entries of one flash page, written in turn.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_COUNTER_JOURNAL_H_
#define IN2_SYSTEMB_COUNTER_JOURNAL_H_

#include <sblib/platform.h>

#include <cstdint>

/// The flash area of the journal: whole flash sectors, behind the persistent storage the sblib itself uses
struct CounterJournalRegion
{
    uint8_t* start;       //!< first octet, the start of a flash sector
    uint32_t sectorCount; //!< number of flash sectors
};

/**
 * @brief The area of the flash the journal may erase and program.
 * @details On the RP2350 it is the front of the persistent storage, up to the region of the user EEPROM (defined in
 *          counter_journal_region.cpp). The host tests define it for the emulated flash.
 */
CounterJournalRegion counterJournalRegion();

/**
 * @brief Keeps a block of data in the flash so that it survives a power failure, and gives back the newest one.
 * @details An entry is one flash page: identification, format version, length, running number, the data and a CRC-32
 *          over all of it. Entries are appended page by page through the region and round again. A sector is erased
 *          only when the next entry needs it, never the one that holds the newest entry. An entry is programmed only
 *          into a blank page. At the start the valid entry with the highest running number counts; torn entries and
 *          foreign content are passed over. After a power failure at any point the new or the previous data is read.
 *
 *          Saving takes one flash operation per step(): erase a sector, program a page. A failed operation goes on at
 *          the next place, at most once round the region for one saving, then the saving fails. With less than two
 *          sectors the journal is not usable and keeps nothing.
 *
 *          The journal knows neither the bus nor the meter readings, only a block of data of fixed length.
 */
class CounterJournal
{
public:
    /// How a saving goes on
    enum class Progress : uint8_t
    {
        Busy,  //!< call step() again, in a later pass of the main loop
        Done,  //!< the entry is in the flash
        Failed //!< the flash took no entry in one round, the data is not saved
    };

    static constexpr uint32_t HEADER_SIZE = 12; //!< identification, version, length, running number
    static constexpr uint32_t CRC_SIZE = 4;     //!< the CRC-32 behind the data

    /// The most octets of data an entry holds
    static constexpr uint32_t DATA_SIZE_MAX = FLASH_PAGE_SIZE - HEADER_SIZE - CRC_SIZE;

    /**
     * @brief Looks for the newest valid entry in @p region; nothing in the flash changes.
     * @param journalRegion  the flash area
     * @param dataSize       the length of the data of an entry (at most DATA_SIZE_MAX), entries of another length or
     *                       version are foreign
     */
    void begin(const CounterJournalRegion& journalRegion, uint32_t dataSize);

    /// true if the region has at least two sectors: only then the journal keeps data
    [[nodiscard]] bool usable() const;

    /// Copies the data of the newest valid entry to @p data; false if there is none
    [[nodiscard]] bool read(uint8_t* data) const;

    /// Prepares an entry with @p data (dataSize octets) and begins a saving, a running saving is given up
    void start(const uint8_t* data);

    /// Does the next flash operation of the saving; one call erases a sector or programs a page
    [[nodiscard]] Progress step();

    /// start() and step() until the saving is over, for the moment before a restart
    [[nodiscard]] bool save(const uint8_t* data);

private:
    [[nodiscard]] uint8_t* pageAddress(uint32_t page) const;
    [[nodiscard]] bool entryValid(uint32_t page, uint32_t* sequenceOfEntry) const;
    [[nodiscard]] bool mayErase(uint32_t page) const;
    [[nodiscard]] Progress program(uint8_t* target);
    void erase(const uint8_t* target);
    void advance();
    void skipSector();

    CounterJournalRegion region = {nullptr, 0};
    uint32_t pageCount = 0;
    uint32_t dataSize = 0;
    bool found = false;      //!< the region holds a valid entry
    uint32_t newestPage = 0; //!< its page
    uint32_t sequence = 0;   //!< its running number
    uint32_t writePage = 0;  //!< where the next entry is tried
    uint32_t attempts = 0;   //!< flash operations and passed pages of the running saving
    bool saving = false;
    alignas(FLASH_RAM_BUFFER_ALIGNMENT) uint8_t entry[FLASH_PAGE_SIZE]; //!< the entry to program, in the RAM
};

#endif /* IN2_SYSTEMB_COUNTER_JOURNAL_H_ */
