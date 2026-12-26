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
#include <sblib/bits.h>
#include <sblib/eib/knx_lpdu.h>
#include <cstring>

namespace
{

// Octets of a cEMI L_Data message, KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.76
constexpr uint8_t CEMI_ADD_INFO_LENGTH_INDEX = 1; //!< Additional info length (AddIL)
constexpr uint8_t CEMI_ADD_INFO_INDEX = 2;        //!< First octet of the additional information
// Octets of the service information, counted from the control field 1
constexpr uint8_t SERVICE_CONTROL1_INDEX = 0;    //!< Control field 1 (Ctrl1)
constexpr uint8_t SERVICE_CONTROL2_INDEX = 1;    //!< Control field 2 (Ctrl2)
constexpr uint8_t SERVICE_SOURCE_INDEX = 2;      //!< Source address high, low
constexpr uint8_t SERVICE_DESTINATION_INDEX = 4; //!< Destination address high, low
constexpr uint8_t SERVICE_LENGTH_INDEX = 6;      //!< Length L: octets after the TPCI octet
constexpr uint8_t SERVICE_TPCI_INDEX = 7;        //!< TPCI, followed by the APDU
//! The TPCI octet is copied together with the APDU
constexpr uint8_t TPCI_LENGTH = 1;
//! Octets of the service information up to and including the TPCI octet
constexpr uint8_t SERVICE_HEADER_LENGTH = SERVICE_TPCI_INDEX + TPCI_LENGTH;
static_assert(CEMI_ADD_INFO_INDEX + SERVICE_HEADER_LENGTH == CEMI_L_DATA_HEADER_LENGTH,
              "the header of a cEMI L_Data message without additional information is MC, AddIL and the service");

/**
 * Index of the control field 1 in a cEMI L_Data message, behind the additional information
 */
constexpr uint16_t serviceIndex(const uint8_t* cemi)
{
    return CEMI_ADD_INFO_INDEX + cemi[CEMI_ADD_INFO_LENGTH_INDEX];
}

/**
 * True if the message is an L_Data.req and its length matches the additional info length and the length field
 */
bool isRequestLengthValid(const uint8_t* cemi, const uint8_t cemiLength)
{
    if (cemiLength < CEMI_ADD_INFO_INDEX || cemi[CEMI_MESSAGE_CODE_INDEX] != L_Data_Req)
    {
        return false;
    }
    const uint16_t service = serviceIndex(cemi);
    if (cemiLength < service + SERVICE_HEADER_LENGTH)
    {
        return false;
    }
    const uint8_t length = cemi[service + SERVICE_LENGTH_INDEX];
    return (length <= CEMI_MAX_APDU_LENGTH) && (cemiLength == service + SERVICE_HEADER_LENGTH + length);
}

/**
 * Control field 2 for a telegram: address type, hop count and extended frame format as on the bus
 * @note KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.77
 */
uint8_t control2FromTelegram(const uint8_t* telegram)
{
    uint8_t control2 = static_cast<uint8_t>(hopCount(telegram) << CEMI_CTRL2_HOP_COUNT_Pos);
    if (isGroupAddress(telegram))
    {
        control2 |= CEMI_CTRL2_GROUP_ADDRESS_Msk;
    }
    return static_cast<uint8_t>(control2 | extendedFrameFormat(telegram));
}

/**
 * Control field 1 for a telegram: frame type, repeat flag and priority as on the bus, broadcast
 * @note KNX Spec. 3.0 3/6/3 4.1.5.3.4 p.80, 4.1.5.3.5 p.81
 */
uint8_t control1FromTelegram(const uint8_t* telegram)
{
    uint8_t control1 = CEMI_CTRL1_BROADCAST_Msk;
    if (frameType(telegram) == FRAME_STANDARD)
    {
        control1 |= CEMI_CTRL1_FRAME_TYPE_STANDARD_Msk;
    }
    if (!isRepeated(telegram))
    {
        control1 |= CEMI_CTRL1_NOT_REPEATED_Msk;
    }
    return static_cast<uint8_t>(control1 | (priority(telegram) << CEMI_CTRL1_PRIORITY_Pos));
}

/**
 * Write an L_Data message (additional info length 0) for a telegram
 * @return The length of the cEMI message
 */
uint8_t writeLData(uint8_t* cemi, const EmiCode messageCode, const uint8_t control1, const uint8_t* telegram)
{
    const uint8_t length = apduLength(telegram);
    cemi[CEMI_MESSAGE_CODE_INDEX] = messageCode;
    cemi[CEMI_ADD_INFO_LENGTH_INDEX] = 0;
    uint8_t* service = &cemi[CEMI_ADD_INFO_INDEX];
    service[SERVICE_CONTROL1_INDEX] = control1;
    service[SERVICE_CONTROL2_INDEX] = control2FromTelegram(telegram);
    const uint16_t source = senderAddress(telegram);
    service[SERVICE_SOURCE_INDEX] = highByte(source);
    service[SERVICE_SOURCE_INDEX + 1] = lowByte(source);
    const uint16_t destination = destinationAddress(telegram);
    service[SERVICE_DESTINATION_INDEX] = highByte(destination);
    service[SERVICE_DESTINATION_INDEX + 1] = lowByte(destination);
    service[SERVICE_LENGTH_INDEX] = length;
    memcpy(&service[SERVICE_TPCI_INDEX], &telegram[tpciIndex(telegram)], TPCI_LENGTH + length);
    return static_cast<uint8_t>(CEMI_L_DATA_HEADER_LENGTH + length);
}

} // namespace

uint8_t CemiFrame::indicationFromTelegram(uint8_t* cemi, const uint8_t* telegram, const uint16_t telegramLength)
{
    // The header up to the TPCI octet must be there, before the length field is read
    const bool tooShort = (telegramLength < LPDU_STANDARD_HEADER_LENGTH) ||
                          ((frameType(telegram) == FRAME_EXTENDED) && (telegramLength < LPDU_EXTENDED_HEADER_LENGTH));
    if (tooShort || (telegramSize(telegram) != telegramLength) || (apduLength(telegram) > CEMI_MAX_APDU_LENGTH))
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
    return (cemi[serviceIndex(cemi) + SERVICE_CONTROL2_INDEX] & CEMI_CTRL2_EXTENDED_FRAME_FORMAT_Msk) == 0;
}

uint16_t CemiFrame::telegramFromRequest(uint8_t* telegram, const uint8_t* cemi, const uint16_t ownAddress)
{
    const uint8_t* service = &cemi[serviceIndex(cemi)];
    const uint8_t control2 = service[SERVICE_CONTROL2_INDEX];
    const auto newPriority = static_cast<KNXPriority>((service[SERVICE_CONTROL1_INDEX] & CEMI_CTRL1_PRIORITY_Msk) >>
                                                      CEMI_CTRL1_PRIORITY_Pos);
    const uint8_t length = service[SERVICE_LENGTH_INDEX];

    // Frame format by the APDU length, then the fields whose position depends on it (initNpdu() in knx_lpdu.h)
    initLpdu(telegram, newPriority, false, FRAME_STANDARD);
    initNpdu(telegram, length);
    if ((control2 & CEMI_CTRL2_GROUP_ADDRESS_Msk) != 0)
    {
        setGroupAddressType(telegram);
    }
    setHopCount(telegram, static_cast<uint8_t>((control2 & CEMI_CTRL2_HOP_COUNT_Msk) >> CEMI_CTRL2_HOP_COUNT_Pos));
    setSenderAddress(telegram, ownAddress);
    setDestinationAddress(telegram,
                          makeWord(service[SERVICE_DESTINATION_INDEX], service[SERVICE_DESTINATION_INDEX + 1]));
    memcpy(&telegram[tpciIndex(telegram)], &service[SERVICE_TPCI_INDEX], TPCI_LENGTH + length);
    return telegramSize(telegram);
}

uint8_t CemiFrame::confirmationFromTelegram(uint8_t* cemi, const uint8_t* telegram)
{
    return writeLData(cemi, L_Data_Con, control1FromTelegram(telegram), telegram);
}

uint8_t CemiFrame::negativeConfirmation(uint8_t* confirmation, const uint8_t* cemi, const uint8_t cemiLength)
{
    if (!isRequestLengthValid(cemi, cemiLength))
    {
        return 0;
    }
    const uint16_t service = serviceIndex(cemi);
    const uint8_t length = cemi[service + SERVICE_LENGTH_INDEX];
    confirmation[CEMI_MESSAGE_CODE_INDEX] = L_Data_Con;
    confirmation[CEMI_ADD_INFO_LENGTH_INDEX] = 0;
    memcpy(&confirmation[CEMI_ADD_INFO_INDEX], &cemi[service], SERVICE_HEADER_LENGTH + length);
    confirmation[CEMI_ADD_INFO_INDEX + SERVICE_CONTROL1_INDEX] |= CEMI_CTRL1_CONFIRM_ERROR_Msk;
    return static_cast<uint8_t>(CEMI_L_DATA_HEADER_LENGTH + length);
}
