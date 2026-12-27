/*
 *  channel_lock.cpp - The lock object of a channel.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "channel_lock.h"

#include "parameters.h"

void ChannelLock::configure(const uint8_t lockOctet)
{
    enabled = (lockOctet != LOCK_NONE);
    isLocked = false;
}

bool ChannelLock::set(const bool newLocked)
{
    if (!enabled || (newLocked == isLocked))
    {
        return false;
    }
    isLocked = newLocked;
    return true;
}
