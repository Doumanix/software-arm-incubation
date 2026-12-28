/*
 *  channel_lock.cpp - The lock object of a channel.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "channel_lock.h"

void ChannelLock::reset()
{
    isLocked = false;
}

bool ChannelLock::set(const bool newLocked)
{
    if (newLocked == isLocked)
    {
        return false;
    }
    isLocked = newLocked;
    return true;
}
