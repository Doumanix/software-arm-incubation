/*
 *  app_fixture.cpp - Builds the in8 application for the host tests
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

// Compile the unchanged application in this test translation unit so its channel
// timers and state can be reset without adding a firmware API.
#include "app_in8.cpp"
#include <cstring>

void resetIn8Application()
{
    for (auto& t: timeout)
    {
        t.stop();
    }
    std::memset(delayTime, 0, sizeof(delayTime));
    std::memset(lastLock, 0, sizeof(lastLock));
    std::memset(channelData, 0, sizeof(channelData));
    params = nullptr;
}
