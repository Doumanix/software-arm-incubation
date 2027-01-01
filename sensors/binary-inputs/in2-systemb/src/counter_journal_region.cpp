/*
 *  counter_journal_region.cpp - The flash area of the counter journal, RP2350.
 *
 *  The area is the front of the persistent storage of the sblib (linker symbol __sblib_storage_start, see
 *  linker/rp2350_storage.ld of the sblib) up to the region of its user EEPROM (EepromPageStore), so every access of
 *  the journal passes the checks of rp2350/iap.cpp of the sblib. The region of the user EEPROM is never touched.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_journal.h"

#include <sblib/eib/eepromStoreRegion.h>

extern "C" uint8_t __sblib_storage_start[];

CounterJournalRegion counterJournalRegion()
{
    const EepromStoreRegion eepromRegion = eepromStoreRegion();
    CounterJournalRegion region = {__sblib_storage_start, 0};
    if (eepromRegion.start > __sblib_storage_start)
    {
        region.sectorCount = static_cast<uint32_t>(eepromRegion.start - __sblib_storage_start) / FLASH_SECTOR_SIZE;
    }
    return region;
}
