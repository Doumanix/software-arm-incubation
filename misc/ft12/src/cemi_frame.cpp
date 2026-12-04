/**************************************************************************//**
 * @file   cemi_frame.cpp
 * @brief  Conversion between cEMI messages and KNX TP1 telegrams, see cemi_frame.h
 ******************************************************************************/

/*
 This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License version 3 as
 published by the Free Software Foundation.
 ---------------------------------------------------------------------------*/

#include "cemi_frame.h"
#include <cstring>
#include <sblib/eib/knx_lpdu.h>

namespace
{

// Octets of a cEMI L_Data message, KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.76
constexpr uint8_t CemiMessageCodeIndex = 0;      //!< Message code (MC)
constexpr uint8_t CemiAddInfoLengthIndex = 1;    //!< Additional info length (AddIL)
constexpr uint8_t CemiAddInfoIndex = 2;          //!< First octet of the additional information
// Octets of the service information, counted from the control field 1
constexpr uint8_t ServiceControl1Index = 0;      //!< Control field 1 (Ctrl1)
constexpr uint8_t ServiceControl2Index = 1;      //!< Control field 2 (Ctrl2)
constexpr uint8_t ServiceSourceIndex = 2;        //!< Source address high, low
constexpr uint8_t ServiceDestinationIndex = 4;   //!< Destination address high, low
constexpr uint8_t ServiceLengthIndex = 6;        //!< Length L: octets after the TPCI octet
constexpr uint8_t ServiceTpciIndex = 7;          //!< TPCI, followed by the APDU
//! Octets of the service information up to and including the TPCI octet
constexpr uint8_t ServiceHeaderLength = ServiceTpciIndex + 1;

// Octets of a cEMI management message for Data Properties, KNX Spec. 3.0 3/6/3 4.1.7.3.1 p.105
constexpr uint8_t PropObjectTypeIndex = 1;       //!< Interface object type high, low
constexpr uint8_t PropObjectInstanceIndex = 3;   //!< Object instance
constexpr uint8_t PropIdIndex = 4;               //!< Property identifier
constexpr uint8_t PropElementsIndex = 5;         //!< Number of elements (bits 4..7), start index high (bits 0..3)
constexpr uint8_t PropStartIndexLowIndex = 6;    //!< Start index low
constexpr uint8_t PropDataIndex = 7;             //!< Data or error code
constexpr uint8_t PropElementsMask = 0xf0;       //!< Number of elements in PropElementsIndex
constexpr uint8_t PropOneElement = 0x10;         //!< Number of elements 1 in PropElementsIndex
constexpr uint8_t PropStartIndexHighMask = 0x0f; //!< Start index high in PropElementsIndex

constexpr uint16_t ObjectTypeCemiServer = 8;     //!< cEMI Server Object, KNX Spec. 3.0 3/7/3 2.2 Table 1 p.6
constexpr uint8_t ObjectInstanceFirst = 1;       //!< First object instance, 3/6/3 4.1.7.3.1 p.105
constexpr uint8_t PidCommMode = 52;              //!< PID_COMM_MODE, 3/6/3 4.2.2.4.1 Table 16 p.115
constexpr uint8_t CommModeDataLinkLayer = 0x00;  //!< Data Link Layer, 3/6/3 4.2.2.4.2 Table 17 p.116

// Error codes of a negative M_PropRead.con / M_PropWrite.con, KNX Spec. 3.0 3/6/3 4.1.7.3.7.2 Table 14 p.108
constexpr uint8_t ErrorOutOfRange = 0x01;        //!< Write value not allowed
constexpr uint8_t ErrorVoidDp = 0x07;            //!< Access to a non existing property

/**
 * Index of the control field 1 in a cEMI L_Data message, behind the additional information
 */
constexpr uint16_t serviceIndex(const uint8_t* cemi)
{
    return CemiAddInfoIndex + cemi[CemiAddInfoLengthIndex];
}

/**
 * True if the message is an L_Data.req and its length matches the additional info length and the length field
 */
bool isRequestLengthValid(const uint8_t* cemi, const uint8_t cemiLength)
{
    if (cemiLength < CemiAddInfoIndex || cemi[CemiMessageCodeIndex] != L_Data_Req)
    {
        return false;
    }
    const uint16_t service = serviceIndex(cemi);
    if (cemiLength < service + ServiceHeaderLength)
    {
        return false;
    }
    const uint8_t apduLength = cemi[service + ServiceLengthIndex];
    return (apduLength <= CEMI_MAX_APDU_LENGTH) && (cemiLength == service + ServiceHeaderLength + apduLength);
}

/**
 * Write an L_Data message (additional info length 0) for a telegram
 * @return The length of the cEMI message
 */
uint8_t writeLData(uint8_t* cemi, const EmiCode messageCode, const uint8_t control1, const uint8_t* telegram)
{
    const uint8_t apduLength = lpduApduLength(telegram);
    cemi[CemiMessageCodeIndex] = messageCode;
    cemi[CemiAddInfoLengthIndex] = 0;
    uint8_t* service = &cemi[CemiAddInfoIndex];
    service[ServiceControl1Index] = control1;
    service[ServiceControl2Index] =
        static_cast<uint8_t>((telegram[lpduAddressTypeIndex(telegram)] & CEMI_CTRL2_ADDRESS_TYPE_HOP_COUNT_Msk) |
                             lpduExtendedFrameFormat(telegram));
    const uint16_t source = lpduSenderAddress(telegram);
    service[ServiceSourceIndex] = static_cast<uint8_t>(source >> 8);
    service[ServiceSourceIndex + 1] = static_cast<uint8_t>(source & 0xff);
    const uint16_t destination = lpduDestinationAddress(telegram);
    service[ServiceDestinationIndex] = static_cast<uint8_t>(destination >> 8);
    service[ServiceDestinationIndex + 1] = static_cast<uint8_t>(destination & 0xff);
    service[ServiceLengthIndex] = apduLength;
    memcpy(&service[ServiceTpciIndex], &telegram[lpduTpciIndex(telegram)], apduLength + 1);
    return static_cast<uint8_t>(CEMI_L_DATA_HEADER_LENGTH + apduLength);
}

/**
 * Control field 1 for a telegram: frame type, repeat flag and priority as on the bus, broadcast
 * @note KNX Spec. 3.0 3/6/3 4.1.5.3.4 p.80, 4.1.5.3.5 p.81
 */
uint8_t control1FromTelegram(const uint8_t* telegram)
{
    uint8_t control1 = CEMI_CTRL1_BROADCAST_Msk;
    if (!isExtendedFrame(telegram))
    {
        control1 |= CEMI_CTRL1_FRAME_TYPE_STANDARD_Msk;
    }
    if ((telegram[0] & LPDU_NOT_REPEATED_Msk) != 0)
    {
        control1 |= CEMI_CTRL1_NOT_REPEATED_Msk;
    }
    const uint8_t priority = (telegram[0] & LPDU_PRIORITY_Msk) >> LPDU_PRIORITY_Pos;
    control1 |= static_cast<uint8_t>(priority << CEMI_CTRL1_PRIORITY_Pos);
    return control1;
}

/**
 * Answer of an M_PropRead.req or M_PropWrite.req: the request header with the confirmation code
 * @return The length of the header
 */
uint8_t propertyResponseHeader(uint8_t* response, const uint8_t* request, const EmiCode messageCode)
{
    memcpy(response, request, PropDataIndex);
    response[CemiMessageCodeIndex] = messageCode;
    return PropDataIndex;
}

/**
 * Negative answer: number of elements 0, start index as in the request, one error code
 * @return The length of the answer
 */
uint8_t negativePropertyResponse(uint8_t* response, const uint8_t errorCode)
{
    response[PropElementsIndex] &= PropStartIndexHighMask;
    response[PropDataIndex] = errorCode;
    return PropDataIndex + 1;
}

/**
 * True if the property is PID_COMM_MODE of the first cEMI Server Object, one element from start index 1
 */
bool isCommMode(const uint8_t* request)
{
    const uint16_t objectType =
        static_cast<uint16_t>(request[PropObjectTypeIndex] << 8 | request[PropObjectTypeIndex + 1]);
    const uint16_t startIndex = static_cast<uint16_t>(
        (request[PropElementsIndex] & PropStartIndexHighMask) << 8 | request[PropStartIndexLowIndex]);
    const uint8_t elements = request[PropElementsIndex] & PropElementsMask;
    return (objectType == ObjectTypeCemiServer) && (request[PropObjectInstanceIndex] == ObjectInstanceFirst) &&
           (request[PropIdIndex] == PidCommMode) && (elements == PropOneElement) && (startIndex == 1);
}

} // namespace

uint8_t CemiFrame::indicationFromTelegram(uint8_t* cemi, const uint8_t* telegram, const uint16_t telegramLength)
{
    // The header up to the TPCI octet must be there, before the length octet is read
    if (telegramLength < LPDU_STANDARD_HEADER_LENGTH ||
        (isExtendedFrame(telegram) && telegramLength < LPDU_EXTENDED_HEADER_LENGTH) ||
        lpduLength(telegram) != telegramLength || lpduApduLength(telegram) > CEMI_MAX_APDU_LENGTH)
    {
        discarded++;
        return 0;
    }
    return writeLData(cemi, L_Data_Ind, control1FromTelegram(telegram), telegram);
}

bool CemiFrame::isValidRequest(const uint8_t* cemi, const uint8_t cemiLength)
{
    if (!isRequestLengthValid(cemi, cemiLength))
    {
        return false;
    }
    // LTE frames (EFF 01xxb) are not supported on TP1 by the ft12
    return (cemi[serviceIndex(cemi) + ServiceControl2Index] & CEMI_CTRL2_EXTENDED_FRAME_FORMAT_Msk) == 0;
}

uint16_t CemiFrame::telegramFromRequest(uint8_t* telegram, const uint8_t* cemi, const uint16_t ownAddress)
{
    const uint8_t* service = &cemi[serviceIndex(cemi)];
    const uint8_t control2 = service[ServiceControl2Index];
    const auto priority = static_cast<KNXPriority>((service[ServiceControl1Index] & CEMI_CTRL1_PRIORITY_Msk) >>
                                                   CEMI_CTRL1_PRIORITY_Pos);
    const uint16_t destination =
        static_cast<uint16_t>(service[ServiceDestinationIndex] << 8 | service[ServiceDestinationIndex + 1]);
    const uint8_t apduLength = service[ServiceLengthIndex];

    // Standard frame first, TPCI and APDU behind it; lpduSetFrameApduLength() moves them for an extended frame
    const uint8_t tpciIndex = lpduInitStandardFrame(telegram, priority, ownAddress, destination,
                                                    (control2 & LPDU_ADDRESS_TYPE_GROUP_Msk) != 0,
                                                    (control2 & LPDU_HOP_COUNT_Msk) >> LPDU_HOP_COUNT_Pos, 0);
    memcpy(&telegram[tpciIndex], &service[ServiceTpciIndex], apduLength + 1);
    lpduSetFrameApduLength(telegram, control2, apduLength);
    // The source address moves from octets 1/2 to 2/3 with the frame format
    lpduSetSenderAddress(telegram, ownAddress);
    return lpduLength(telegram);
}

uint8_t CemiFrame::confirmationFromTelegram(uint8_t* cemi, const uint8_t* telegram, const bool error)
{
    uint8_t control1 = control1FromTelegram(telegram);
    if (error)
    {
        control1 |= CEMI_CTRL1_CONFIRM_ERROR_Msk;
    }
    return writeLData(cemi, L_Data_Con, control1, telegram);
}

uint8_t CemiFrame::negativeConfirmation(uint8_t* confirmation, const uint8_t* cemi, const uint8_t cemiLength)
{
    if (!isRequestLengthValid(cemi, cemiLength))
    {
        return 0;
    }
    const uint16_t service = serviceIndex(cemi);
    const uint8_t apduLength = cemi[service + ServiceLengthIndex];
    confirmation[CemiMessageCodeIndex] = L_Data_Con;
    confirmation[CemiAddInfoLengthIndex] = 0;
    memcpy(&confirmation[CemiAddInfoIndex], &cemi[service], ServiceHeaderLength + apduLength);
    confirmation[CemiAddInfoIndex + ServiceControl1Index] |= CEMI_CTRL1_CONFIRM_ERROR_Msk;
    return static_cast<uint8_t>(CEMI_L_DATA_HEADER_LENGTH + apduLength);
}

uint8_t CemiFrame::managementResponse(uint8_t* response, const uint8_t* request, const uint8_t requestLength)
{
    if (requestLength == 0)
    {
        return 0;
    }
    switch (request[CemiMessageCodeIndex])
    {
        case M_Reset_Req: // 3/6/3 4.1.7.5 p.111
            response[CemiMessageCodeIndex] = M_Reset_Ind;
            return 1;

        case M_PropRead_Req: // 3/6/3 4.1.7.3.2, 4.1.7.3.3 p.106
        {
            if (requestLength != PropDataIndex)
            {
                return 0;
            }
            const uint8_t length = propertyResponseHeader(response, request, M_PropRead_Con);
            if (!isCommMode(request))
            {
                return negativePropertyResponse(response, ErrorVoidDp);
            }
            response[length] = CommModeDataLinkLayer;
            return length + 1;
        }

        case M_PropWrite_Req: // 3/6/3 4.1.7.3.4, 4.1.7.3.5 p.107
        {
            if (requestLength < PropDataIndex)
            {
                return 0;
            }
            const uint8_t length = propertyResponseHeader(response, request, M_PropWrite_Con);
            if (!isCommMode(request))
            {
                return negativePropertyResponse(response, ErrorVoidDp);
            }
            if (requestLength != PropDataIndex + 1 || request[PropDataIndex] != CommModeDataLinkLayer)
            {
                return negativePropertyResponse(response, ErrorOutOfRange);
            }
            return length;
        }

        default:
            return 0;
    }
}
