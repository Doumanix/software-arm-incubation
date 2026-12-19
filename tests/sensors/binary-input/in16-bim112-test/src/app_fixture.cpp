/*
 *  app_fixture.cpp - Builds the in16 application for the host tests
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

// Compile the unchanged application in this test translation unit so its channel
// and logic tables can be reset without adding a firmware API.
#include "app_in.cpp"

void resetIn16Application()
{
    // initApplication() creates the channels and logic blocks with new and sets only the
    // configured logic blocks, so drop the ones of the previous case. Their memory is not freed.
    memset(channelConfig, 0, sizeof(channelConfig));
    memset(logicConfig, 0, sizeof(logicConfig));
}
