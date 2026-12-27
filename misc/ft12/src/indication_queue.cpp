/*
 *  indication_queue.cpp - Telegrams from the bus that wait for the FT1.2 interface
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "indication_queue.h"
#include <cstring>

bool IndicationQueue::put(const uint8_t* telegram, const uint16_t telegramLength)
{
    if ((telegramLength == 0) || (telegramLength + LENGTH_FIELD_LENGTH > SIZE - used))
    {
        return false;
    }
    memcpy(&buffer[used], &telegramLength, LENGTH_FIELD_LENGTH);
    memcpy(&buffer[used + LENGTH_FIELD_LENGTH], telegram, telegramLength);
    used += telegramLength + LENGTH_FIELD_LENGTH;
    return true;
}

const uint8_t* IndicationQueue::front(uint16_t& telegramLength) const
{
    if (empty())
    {
        telegramLength = 0;
        return nullptr;
    }
    memcpy(&telegramLength, buffer, LENGTH_FIELD_LENGTH);
    return &buffer[LENGTH_FIELD_LENGTH];
}

void IndicationQueue::take()
{
    uint16_t telegramLength = 0;
    if (front(telegramLength) == nullptr)
    {
        return;
    }
    const uint16_t entryLength = telegramLength + LENGTH_FIELD_LENGTH;
    used -= entryLength;
    memmove(buffer, &buffer[entryLength], used);
}

void IndicationQueue::clear()
{
    used = 0;
}
