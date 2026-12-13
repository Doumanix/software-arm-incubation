/*
 *  pending_data_request.cpp - A received L_Data.req that waits for the send buffer of the bus
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "pending_data_request.h"

DataRequestAction PendingDataRequest::received(const uint8_t* /*frame*/, const FtFrameLength /*frameLength*/,
                                               const bool /*repetition*/, const bool /*sendBufferFree*/,
                                               const uint8_t /*heldUserDataLength*/) const
{
    // Current behaviour: every frame is processed at once, a L_Data.req waits there for the send buffer
    return DataRequestAction::Accept;
}

bool PendingDataRequest::store(const uint8_t* /*frame*/, const FtFrameLength /*frameLength*/)
{
    return false;
}

bool PendingDataRequest::processNow(const bool /*sendBufferFree*/, const uint8_t /*heldUserDataLength*/,
                                    const bool /*frameInReception*/) const
{
    return false;
}

const uint8_t* PendingDataRequest::frame() const
{
    return storedFrame;
}

FtFrameLength PendingDataRequest::frameLength() const
{
    return storedFrameLength;
}

void PendingDataRequest::release()
{
    storedFrameLength = 0;
}

void PendingDataRequest::reset()
{
    storedFrameLength = 0;
}
