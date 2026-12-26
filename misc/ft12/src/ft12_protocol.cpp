/**************************************************************************//**
 * @addtogroup SBLIB_MAIN_GROUP Main Group Description
 * @defgroup SBLIB_SUB_GROUP_1 Sub Group 1 Description
 * @ingroup SBLIB_MAIN_GROUP
 * @brief   
 * @details 
 *
 *
 * @{
 *
 * @file   ft12_protocol.cpp
 * @author Darthyson <darth@maptrack.de> Copyright (c) 2022
 * @bug No known bugs.
 ******************************************************************************/

/*
 This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License version 3 as
 published by the Free Software Foundation.
 ---------------------------------------------------------------------------*/

#include "ft12_protocol.h"
#include <sblib/eib/bcu_const.h>
//#include "debug_handler.h"

uint8_t controlFieldToByte(const FtControlField& cf)
{
    uint8_t result = 0;
    if (cf.fromBCUtoDevice) // DIR bit 7 (physical transmission direction)
    {
        result |= 0x80;
    }

    if (cf.isRequest) // PRM bit 6 (primary message)
    {
        result |= 0x40;
    }
    if (cf.frameCountBitValid) // FCV bit 4 (frame count bit valid)
    {
        result |= 0x10;
        if (cf.frameCountBit) // FCB bit 5 (frame count bit)
        {
            result |= 0x20;
        }
    }
    result |= cf.functionCode & 0x0f; // bit 0-3 function code
    return result;
}

FtControlField controlFieldFromByte(const uint8_t& controlByte)
{
    FtControlField cf{};
    cf.fromBCUtoDevice = controlByte & 0x80;    // DIR bit 7 (physical transmission direction)
    cf.isRequest = controlByte & 0x40;          // PRM bit 6 (primary message)
    cf.frameCountBit = controlByte & 0x20;      // FCB bit 5 (frame count bit)
    cf.frameCountBitValid = controlByte & 0x10; // FCV bit 4 (frame count bit valid)
    cf.functionCode = static_cast<FtFunctionCode>(controlByte & 0x0f); // bit 0-3 function code
    return cf;
}

FtError isValidFixedFrameHeader(const uint8_t* frame, const uint8_t frameLength)
{
    // check length too short
    if (frameLength < FIXED_FRAME_LENGTH)
    {
        return FtError::FT_TOO_SHORT;
    }

    // check length to long
    if (frameLength > FIXED_FRAME_LENGTH)
    {
        return FtError::FT_TOO_LONG;
    }

    // check start byte
    if (frame[0] != FT_FIXED_START)
    {
        return FtError::FT_INVALID_START;
    }

    // check end byte
    if (frame[3] != FT_END)
    {
        return FtError::FT_INVALID_END;
    }

    // check that control field equals checksum
    if (frame[1] != frame[2])
    {
        return FtError::FT_INVALID_CHECKSUM;
    }

    return FtError::FT_NO_ERROR;
}

uint8_t calcCheckSum(const uint8_t* frame, const uint8_t& userDataLength)
{
    // checksum = arithmetic sum modulo 256 over all user data bytes
    uint8_t checkSum = 0;
    for (uint8_t i = 0; i < userDataLength; i++)
    {
        checkSum += frame[4 + i];
    }
    return checkSum;
}

FtError isValidVariableFrameHeader(const uint8_t* frame, const FtFrameLength frameLength)
{
    if (frameLength < VARIABLE_FRAME_HEADER_LENGTH)
    {
        return FtError::FT_TOO_SHORT;
    }

    if (frame[0] != FT_VARIABLE_START)
    {
        return FtError::FT_INVALID_START;
    }

    if (frame[0] != frame[3])
    {
        //4. byte doesn't match start byte
        return FtError::FT_INVALID_START;
    }

    if (frame[1] != frame[2])
    {
        // mismatch of both length bytes
        return FtError::FT_INVALID_LENGTH;
    }

    if (frame[frameLength - 1] != FT_END)
    {
        return FtError::FT_INVALID_END;
    }

    const uint8_t userDataLength = frame[1];
    if (frameLength != (userDataLength + VARIABLE_FRAME_HEADER_LENGTH))
    {
        // length mismatch
        if (frameLength > (userDataLength + VARIABLE_FRAME_HEADER_LENGTH))
        {
            // length now to long
            return FtError::FT_TOO_LONG;
        }
        // length yet to short
        return FtError::FT_TOO_SHORT;
    }

    if (calcCheckSum(frame, userDataLength) != frame[frameLength - 2])
    {
        // checksum mismatch
        return FtError::FT_INVALID_CHECKSUM;
    }

    return FtError::FT_NO_ERROR;
}

uint8_t statusResponseControlField()
{
    constexpr uint8_t DIR = 1 << 7; // BAU (bus access unit) to external station
    constexpr uint8_t PRM = 0 << 6; // Message from responding station
    constexpr uint8_t RES = 0 << 5; // reserved
    constexpr uint8_t DFC = 0;      // Data flow control (bit 4), never set by the BAU
    return DIR | PRM | RES | DFC | FC_RESPOND_STATUS;
}

bool fixedFrameAcknowledged(const FtControlField& cf)
{
    if (cf.isRequest && (cf.functionCode == FC_REQ_STATUS))
    {
        // REQUEST/RESPOND: the RESPOND frame is the answer, no ACK before it
        return false;
    }
    return true;
}

bool frameCountBitAfterAck(const bool frameCountBit, const FtFrameLength waitingFrameLength)
{
    if (waitingFrameLength == 0)
    {
        // ACK of a repetition whose service already ended with the ACK of an earlier transmission
        return frameCountBit;
    }
    return !frameCountBit;
}

bool frameCountBitAfterRepeatLimit(const bool frameCountBit)
{
    return !frameCountBit;
}

bool newFrameWaits(const FtFrameLength waitingFrameLength)
{
    return waitingFrameLength != 0;
}

bool receivedFrameAccepted(const uint8_t heldUserDataLength, const bool repetition)
{
    return (heldUserDataLength == 0) || repetition;
}

bool Ft12ReceiveState::repeated(const bool frameCountBit, const uint8_t checkSum) const
{
    if ((frameCountBit != processedFrameCountBit) || (processedCheckSum == InvalidCheckSum))
    {
        return false;
    }
    return checkSum == processedCheckSum;
}

void Ft12ReceiveState::processed(const bool frameCountBit, const uint8_t checkSum)
{
    processedFrameCountBit = frameCountBit;
    processedCheckSum = checkSum;
}

void Ft12ReceiveState::reset()
{
    processedFrameCountBit = true;
    processedCheckSum = InvalidCheckSum;
}

uint32_t ackTimeoutMs(const FtFrameLength frameLength, const uint32_t baudRate, const uint32_t exchangeTimeoutMs)
{
    constexpr uint32_t MILLISECONDS_PER_SECOND = 1000;
    const uint32_t frameBits = frameLength * FT12_CHARACTER_BITS;
    // Rounded up to full milliseconds
    const uint32_t frameMs = (frameBits * MILLISECONDS_PER_SECOND + baudRate - 1) / baudRate;
    return frameMs + exchangeTimeoutMs;
}

#if defined(FT12_CEMI)
FtFrameLength transmitChunkLength(const FtFrameLength remainingLength)
{
    if (remainingLength > FT12_TRANSMIT_BUFFER_CAPACITY)
    {
        return FT12_TRANSMIT_BUFFER_CAPACITY;
    }
    return remainingLength;
}
#endif

bool peiSwitchSystemStatus(const uint8_t* payload, const uint8_t length, uint8_t& systemStatus)
{
    constexpr uint8_t NETWORK_LAYER_REDIRECTION_INDEX = 1; //!< Octet 3: LL (bits 4..7), NL (bits 0..3)
    constexpr uint8_t NETWORK_LAYER_REDIRECTION_Msk = 0x0f;
    if (length < PEI_SWITCH_PAYLOAD_LENGTH)
    {
        return false;
    }
    if (payload[PEI_SWITCH_SYSTEM_STATUS_INDEX] != PEI_SWITCH_KEEP_SYSTEM_STATUS)
    {
        systemStatus = payload[PEI_SWITCH_SYSTEM_STATUS_INDEX];
    }

    // Network Layer redirected to the PEI: Data Link Layer mode, also Busmonitor mode (3/6/3 3.1.4 p.16)
    const auto networkLayer =
        static_cast<Emi2ModuleID>(payload[NETWORK_LAYER_REDIRECTION_INDEX] & NETWORK_LAYER_REDIRECTION_Msk);
    const bool linkLayerMode = networkLayer == EMI2_MODULE_PEI;
    const bool transportLayerOn = (systemStatus & BCU_STATUS_TRANSPORT_LAYER) != 0;
    if (linkLayerMode == transportLayerOn)
    {
        systemStatus ^= BCU_STATUS_PARITY | BCU_STATUS_TRANSPORT_LAYER; // toggle transport layer and parity bit
    }
    return true;
}


/** @}*/
