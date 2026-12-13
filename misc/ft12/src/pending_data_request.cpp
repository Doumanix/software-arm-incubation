/*
 *  pending_data_request.cpp - A received L_Data.req that waits for the send buffer of the bus
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "pending_data_request.h"
#include <cstring>

namespace
{

/**
 * \brief Shortest variable frame with a message code: header and user data of the control field and the message code.
 * \note KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23 Frame format; the message code of a L_Data.req is the same in EMI 2 and
 *       cEMI, 3/6/3 4.1.3.2 p.60
 */
constexpr FtFrameLength ShortestMessageFrame = VARIABLE_FRAME_HEADER_LENGTH + VARIABLE_FRAME_USER_DATA_LENGTH_MIN;

} // namespace

DataRequestAction PendingDataRequest::received(const uint8_t* frame, const FtFrameLength frameLength,
                                               const bool repetition, const bool sendBufferFree,
                                               const uint8_t heldUserDataLength) const
{
    if ((frameLength < ShortestMessageFrame) || (frameLength > FT_FRAME_SIZE) ||
        (frame[MESSAGE_CODE_INDEX] != L_Data_Req) || repetition)
    {
        // Needs no send buffer, or is dropped after its ACK as a repetition
        return DataRequestAction::Accept;
    }

    if (storedFrameLength != 0)
    {
        // This frame is complete, its ACK goes before the L_Data.con of the stored request
        constexpr bool frameInReception = false;
        if (processNow(sendBufferFree, heldUserDataLength, frameInReception))
        {
            // The stored request goes after the ACK of this frame and takes the send buffer, this one waits for it
            return DataRequestAction::ProcessStoredThenStore;
        }
        // The store is full, the stored request goes first
        return DataRequestAction::Reject;
    }

    if (sendBufferFree)
    {
        return DataRequestAction::Accept;
    }
    return DataRequestAction::Store;
}

bool PendingDataRequest::store(const uint8_t* frame, const FtFrameLength frameLength)
{
    if ((storedFrameLength != 0) || (frameLength > FT_FRAME_SIZE))
    {
        return false;
    }
    memcpy(storedFrame, frame, frameLength);
    storedFrameLength = frameLength;
    return true;
}

bool PendingDataRequest::processNow(const bool sendBufferFree, const uint8_t heldUserDataLength,
                                    const bool frameInReception) const
{
    return (storedFrameLength != 0) && sendBufferFree && (heldUserDataLength == 0) && !frameInReception;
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
