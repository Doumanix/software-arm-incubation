/*
 *  counter_journal_region.cpp - The flash area of the counter journal on the emulated flash of the host tests.
 *
 *  The emulated flash has 16 sectors. The last five are the region of the user EEPROM (EepromPageStore on the RP2350,
 *  the last one also the user EEPROM sector of ScenarioDevice::start()), the three before them are the journal, as on
 *  the RP2350 (counter_journal_region.cpp of the application).
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_journal.h"

#include <sblib/internal/iap.h>

namespace
{
    constexpr unsigned int JOURNAL_FIRST_SECTOR = 8;
    constexpr uint32_t JOURNAL_SECTORS = 3;
} // namespace

CounterJournalRegion counterJournalRegion()
{
    return {iapAddressOfSector(JOURNAL_FIRST_SECTOR), JOURNAL_SECTORS};
}
