/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "cemi_frame.h"

#include <sblib/bits.h>
#include <sblib/eib/knx_lpdu.h>

#include <vector>

#include <catch.hpp>

namespace
{

using Data = std::vector<uint8_t>;

// Octets of a cEMI L_Data message without additional information, KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.76
constexpr uint8_t CEMI_MESSAGE_CODE = 0;    //!< MC
constexpr uint8_t CEMI_ADD_INFO_LENGTH = 1; //!< AddIL
constexpr uint8_t CEMI_CONTROL1 = 2;        //!< Ctrl1
constexpr uint8_t CEMI_CONTROL2 = 3;        //!< Ctrl2
constexpr uint8_t CEMI_SOURCE = 4;          //!< SAH, SAL
constexpr uint8_t CEMI_DESTINATION = 6;     //!< DAH, DAL
constexpr uint8_t CEMI_LENGTH = 8;          //!< L: octets after the TPCI octet
constexpr uint8_t CEMI_TPCI = 9;            //!< TPCI, followed by the APDU
constexpr uint8_t CEMI_HEADER = 10;         //!< Octets up to and including the TPCI octet

// Message codes, KNX Spec. 3.0 3/6/3 4.1.5.3.3 p.78, 4.1.5.3.4 p.80, 4.1.5.3.5 p.81
constexpr uint8_t L_DATA_REQ = 0x11;
constexpr uint8_t L_DATA_CON = 0x2e;
constexpr uint8_t L_DATA_IND = 0x29;

// Control field 1, KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.76f
constexpr uint8_t CONTROL1_STANDARD = 0x80;        //!< FT 1: standard frame
constexpr uint8_t CONTROL1_NOT_REPEATED = 0x20;    //!< R 1: not repeated
constexpr uint8_t CONTROL1_BROADCAST = 0x10;       //!< SB 1: broadcast
constexpr uint8_t CONTROL1_PRIORITY_LOW = 0x0c;    //!< P: low priority (3 in bits 2..3)
constexpr uint8_t CONTROL1_PRIORITY_SYSTEM = 0x00; //!< P: system priority (00b)
constexpr uint8_t CONTROL1_PRIORITY_NORMAL = 0x04; //!< P: normal priority (01b)
constexpr uint8_t CONTROL1_PRIORITY_URGENT = 0x08; //!< P: urgent priority (10b)
constexpr uint8_t CONTROL1_ERROR = 0x01;           //!< C: error in L_Data.con
// Control field 2, KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.77: AT in bit 7, hop count in bits 4..6, EFF in bits 0..3
constexpr uint8_t CONTROL2_GROUP = 0x80;      //!< AT 1: group address
constexpr uint8_t CONTROL2_INDIVIDUAL = 0x00; //!< AT 0: individual address
constexpr uint8_t CONTROL2_HOP0 = 0x00;       //!< Hop count 0
constexpr uint8_t CONTROL2_HOP6 = 0x60;       //!< Hop count 6
constexpr uint8_t CONTROL2_HOP7 = 0x70;       //!< Hop count 7
constexpr uint8_t CONTROL2_EFF_Msk = 0x0f;    //!< EFF in bits 0..3
constexpr uint8_t CONTROL2_EFF_LTE = 0x04;    //!< EFF 01xxb: LTE frame

// Hop counts 0..7 of the network control field, KNX Spec. 3.0 3/3/3 2.1 p.6 Figure 3
constexpr uint8_t HOP0 = 0;
constexpr uint8_t HOP6 = 6;
constexpr uint8_t HOP7 = 7;

// Lengths, KNX Spec. 3.0 3/2/2 2.2.4, 2.2.5 and 3/6/3 4.1.5.3.2
constexpr uint8_t STANDARD_APDU_MAX = 15; //!< Longest APDU of a standard frame
constexpr uint8_t EXTENDED_APDU_MIN = 16; //!< Shortest APDU that needs an extended frame
constexpr uint8_t FT_APDU_MAX = 244;      //!< FT1.2 length 255 - control field 1 - cEMI header 10
constexpr uint8_t STANDARD_HEADER = 7;    //!< Standard frame up to and including the TPCI octet
constexpr uint8_t EXTENDED_HEADER = 8;    //!< Extended frame up to and including the TPCI octet
// Telegram buffer of the sblib for the longest APDU: extended frame up to the TPCI octet, APDU, check octet
// (KNX Spec. 3.0 3/2/2 2.2.5)
constexpr uint16_t TELEGRAM_BUFFER = EXTENDED_HEADER + LPDU_EXTENDED_MAX_APDU_LENGTH + LPDU_CHECKSUM_LENGTH;

constexpr uint16_t SENDER = 0x110a;             //!< 1.1.10
constexpr uint16_t OWN_ADDRESS = 0x11fe;        //!< 1.1.254, FT_OWN_KNX_ADDRESS in config.h
constexpr uint16_t GROUP_ADDRESS = 0x0a03;      //!< 1/2/3
constexpr uint16_t INDIVIDUAL_ADDRESS = 0x1105; //!< 1.1.5

/** TPCI 0x00 and an APDU 1, 2, 3, ... */
Data npdu(const uint8_t apduLength)
{
    Data result(apduLength + 1);
    for (size_t i = 1; i < result.size(); ++i)
    {
        result[i] = static_cast<uint8_t>(i);
    }
    return result;
}

/**
 * A telegram from the bus, built with the LPDU functions of the sblib, by default low priority and not repeated;
 * the frame format follows the APDU length (initNpdu())
 */
Data busTelegram(const uint8_t apduLength, const uint8_t hopCount = HOP6, const bool group = true,
                 const uint16_t destination = GROUP_ADDRESS, const KNXPriority telegramPriority = PRIORITY_LOW,
                 const bool repeated = false)
{
    Data telegram(TELEGRAM_BUFFER);
    initLpdu(telegram.data(), telegramPriority, repeated, FRAME_STANDARD);
    initNpdu(telegram.data(), apduLength);
    if (group)
    {
        setGroupAddressType(telegram.data());
    }
    setHopCount(telegram.data(), hopCount);
    setSenderAddress(telegram.data(), SENDER);
    setDestinationAddress(telegram.data(), destination);
    const Data data = npdu(apduLength);
    std::copy(data.begin(), data.end(), telegram.begin() + tpciIndex(telegram.data()));
    telegram.resize(tpciIndex(telegram.data()) + data.size());
    return telegram;
}

/** An L_Data.req from the cEMI client */
Data request(const uint8_t apduLength, const uint8_t control1, const uint8_t control2, const Data& addInfo = {},
             const uint16_t destination = GROUP_ADDRESS)
{
    Data cemi { L_DATA_REQ, static_cast<uint8_t>(addInfo.size()) };
    cemi.insert(cemi.end(), addInfo.begin(), addInfo.end());
    const Data service { control1, control2, 0, 0, static_cast<uint8_t>(highByte(destination)),
                         static_cast<uint8_t>(lowByte(destination)), apduLength };
    cemi.insert(cemi.end(), service.begin(), service.end());
    const Data data = npdu(apduLength);
    cemi.insert(cemi.end(), data.begin(), data.end());
    return cemi;
}

/** The NPDU (TPCI and APDU) of a cEMI L_Data message without additional information */
Data cemiNpdu(const Data& cemi, const uint8_t length)
{
    return Data(cemi.begin() + CEMI_TPCI, cemi.begin() + length);
}

/** The NPDU of a telegram */
Data telegramNpdu(const Data& telegram, const uint16_t length)
{
    return Data(telegram.begin() + tpciIndex(telegram.data()), telegram.begin() + length);
}

} // namespace

TEST_CASE("A standard frame from the bus becomes an L_Data.ind", "[CemiFrame]")
{
    const Data telegram = busTelegram(STANDARD_APDU_MAX);
    CemiFrame cemiFrame;
    Data cemi(CEMI_MAX_LENGTH);

    const uint8_t length = cemiFrame.indicationFromTelegram(cemi.data(), telegram.data(), telegram.size());

    REQUIRE(telegram.size() == static_cast<size_t>(STANDARD_HEADER + STANDARD_APDU_MAX));
    REQUIRE(length == CEMI_HEADER + STANDARD_APDU_MAX);
    REQUIRE(cemi[CEMI_MESSAGE_CODE] == L_DATA_IND);
    REQUIRE(cemi[CEMI_ADD_INFO_LENGTH] == 0);
    REQUIRE(cemi[CEMI_CONTROL1] ==
            (CONTROL1_STANDARD | CONTROL1_NOT_REPEATED | CONTROL1_BROADCAST | CONTROL1_PRIORITY_LOW));
    REQUIRE(cemi[CEMI_CONTROL2] == (CONTROL2_GROUP | CONTROL2_HOP6));
    REQUIRE(cemi[CEMI_SOURCE] == highByte(SENDER));
    REQUIRE(cemi[CEMI_SOURCE + 1] == lowByte(SENDER));
    REQUIRE(cemi[CEMI_DESTINATION] == highByte(GROUP_ADDRESS));
    REQUIRE(cemi[CEMI_DESTINATION + 1] == lowByte(GROUP_ADDRESS));
    REQUIRE(cemi[CEMI_LENGTH] == STANDARD_APDU_MAX);
    REQUIRE(cemiNpdu(cemi, length) == npdu(STANDARD_APDU_MAX));
    REQUIRE(cemiFrame.discardedTelegrams() == 0);
}

TEST_CASE("An extended frame from the bus becomes an L_Data.ind with FT 0 and EFF 0", "[CemiFrame]")
{
    const uint8_t apduLength = GENERATE(EXTENDED_APDU_MIN, FT_APDU_MAX);
    const Data telegram = busTelegram(apduLength);
    CemiFrame cemiFrame;
    Data cemi(CEMI_MAX_LENGTH);

    const uint8_t length = cemiFrame.indicationFromTelegram(cemi.data(), telegram.data(), telegram.size());

    REQUIRE(telegram.size() == static_cast<size_t>(EXTENDED_HEADER + apduLength));
    REQUIRE(length == CEMI_HEADER + apduLength);
    REQUIRE(cemi[CEMI_MESSAGE_CODE] == L_DATA_IND);
    REQUIRE(cemi[CEMI_CONTROL1] == (CONTROL1_NOT_REPEATED | CONTROL1_BROADCAST | CONTROL1_PRIORITY_LOW));
    REQUIRE(cemi[CEMI_CONTROL2] == (CONTROL2_GROUP | CONTROL2_HOP6));
    REQUIRE(cemi[CEMI_SOURCE] == highByte(SENDER));
    REQUIRE(cemi[CEMI_SOURCE + 1] == lowByte(SENDER));
    REQUIRE(cemi[CEMI_DESTINATION] == highByte(GROUP_ADDRESS));
    REQUIRE(cemi[CEMI_DESTINATION + 1] == lowByte(GROUP_ADDRESS));
    REQUIRE(cemi[CEMI_LENGTH] == apduLength);
    REQUIRE(cemiNpdu(cemi, length) == npdu(apduLength));
}

TEST_CASE("The hop count of a frame from the bus goes unchanged into Ctrl2", "[CemiFrame]")
{
    // Standard and extended frame, hop count 0, 6 and 7 (KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.77, 3/3/3 2.1 p.6)
    const uint8_t apduLength = GENERATE(STANDARD_APDU_MAX, EXTENDED_APDU_MIN);
    const auto [hopCount, control2Hop] = GENERATE(table<uint8_t, uint8_t>(
        {{HOP0, CONTROL2_HOP0}, {HOP6, CONTROL2_HOP6}, {HOP7, CONTROL2_HOP7}}));
    const Data telegram = busTelegram(apduLength, hopCount);
    CemiFrame cemiFrame;
    Data cemi(CEMI_MAX_LENGTH);

    REQUIRE(cemiFrame.indicationFromTelegram(cemi.data(), telegram.data(), telegram.size()) ==
            CEMI_HEADER + apduLength);
    REQUIRE(cemi[CEMI_CONTROL2] == (CONTROL2_GROUP | control2Hop));
}

TEST_CASE("An individual destination address from the bus keeps AT 0", "[CemiFrame]")
{
    const uint8_t apduLength = GENERATE(STANDARD_APDU_MAX, EXTENDED_APDU_MIN);
    const Data telegram = busTelegram(apduLength, HOP7, false, INDIVIDUAL_ADDRESS);
    CemiFrame cemiFrame;
    Data cemi(CEMI_MAX_LENGTH);

    REQUIRE(cemiFrame.indicationFromTelegram(cemi.data(), telegram.data(), telegram.size()) ==
            CEMI_HEADER + apduLength);
    REQUIRE(cemi[CEMI_CONTROL2] == (CONTROL2_INDIVIDUAL | CONTROL2_HOP7));
    REQUIRE(cemi[CEMI_DESTINATION] == highByte(INDIVIDUAL_ADDRESS));
    REQUIRE(cemi[CEMI_DESTINATION + 1] == lowByte(INDIVIDUAL_ADDRESS));
}

TEST_CASE("A frame from the bus that does not fit into a FT1.2 frame is discarded and counted", "[CemiFrame]")
{
    const Data tooLong = busTelegram(FT_APDU_MAX + 1);
    const Data longest = busTelegram(FT_APDU_MAX);
    CemiFrame cemiFrame;
    Data cemi(CEMI_MAX_LENGTH);

    REQUIRE(cemiFrame.indicationFromTelegram(cemi.data(), tooLong.data(), tooLong.size()) == 0);
    REQUIRE(cemiFrame.discardedTelegrams() == 1);
    REQUIRE(cemiFrame.indicationFromTelegram(cemi.data(), longest.data(), longest.size()) == CEMI_HEADER + FT_APDU_MAX);
    REQUIRE(cemiFrame.discardedTelegrams() == 1);
}

TEST_CASE("A frame from the bus with a wrong length is discarded", "[CemiFrame]")
{
    Data telegram = busTelegram(EXTENDED_APDU_MIN);
    CemiFrame cemiFrame;
    Data cemi(CEMI_MAX_LENGTH);

    // The length field says more octets than were received; shorter than the header of a standard frame
    REQUIRE(cemiFrame.indicationFromTelegram(cemi.data(), telegram.data(), telegram.size() - 1) == 0);
    REQUIRE(cemiFrame.indicationFromTelegram(cemi.data(), telegram.data(), STANDARD_HEADER - 1) == 0);
    REQUIRE(cemiFrame.discardedTelegrams() == 2);
}

TEST_CASE("An L_Data.req with an APDU of 15 octets becomes a standard frame", "[CemiFrame]")
{
    const Data cemi =
        request(STANDARD_APDU_MAX, CONTROL1_STANDARD | CONTROL1_PRIORITY_LOW, CONTROL2_GROUP | CONTROL2_HOP6);
    Data telegram(TELEGRAM_BUFFER);

    REQUIRE(CemiFrame::isValidRequest(cemi.data(), cemi.size()));
    const uint16_t length = CemiFrame::telegramFromRequest(telegram.data(), cemi.data(), OWN_ADDRESS);

    REQUIRE(length == STANDARD_HEADER + STANDARD_APDU_MAX);
    REQUIRE(frameType(telegram.data()) == FRAME_STANDARD);
    REQUIRE(priority(telegram.data()) == PRIORITY_LOW);
    REQUIRE(senderAddress(telegram.data()) == OWN_ADDRESS);
    REQUIRE(destinationAddress(telegram.data()) == GROUP_ADDRESS);
    REQUIRE(isGroupAddress(telegram.data()));
    REQUIRE(hopCount(telegram.data()) == HOP6);
    REQUIRE(apduLength(telegram.data()) == STANDARD_APDU_MAX);
    REQUIRE(telegramNpdu(telegram, length) == npdu(STANDARD_APDU_MAX));
}

TEST_CASE("An L_Data.req with a longer APDU becomes an extended frame with EFF 0", "[CemiFrame]")
{
    const uint8_t length = GENERATE(EXTENDED_APDU_MIN, FT_APDU_MAX);
    const Data cemi = request(length, CONTROL1_PRIORITY_LOW, CONTROL2_GROUP | CONTROL2_HOP6);
    Data telegram(TELEGRAM_BUFFER);

    REQUIRE(CemiFrame::isValidRequest(cemi.data(), cemi.size()));
    const uint16_t telegramLength = CemiFrame::telegramFromRequest(telegram.data(), cemi.data(), OWN_ADDRESS);

    REQUIRE(telegramLength == EXTENDED_HEADER + length);
    REQUIRE(frameType(telegram.data()) == FRAME_EXTENDED);
    REQUIRE(extendedFrameFormat(telegram.data()) == 0);
    REQUIRE(priority(telegram.data()) == PRIORITY_LOW);
    REQUIRE(senderAddress(telegram.data()) == OWN_ADDRESS);
    REQUIRE(destinationAddress(telegram.data()) == GROUP_ADDRESS);
    REQUIRE(isGroupAddress(telegram.data()));
    REQUIRE(hopCount(telegram.data()) == HOP6);
    REQUIRE(apduLength(telegram.data()) == length);
    REQUIRE(telegramNpdu(telegram, telegramLength) == npdu(length));
}

TEST_CASE("The hop count of an L_Data.req goes unchanged into the telegram", "[CemiFrame]")
{
    // Standard and extended frame, hop count 0, 6 and 7 (KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.77, 3/3/3 2.1 p.6)
    const uint8_t length = GENERATE(STANDARD_APDU_MAX, EXTENDED_APDU_MIN);
    const auto [hopCountReq, control2Hop] = GENERATE(table<uint8_t, uint8_t>(
        {{HOP0, CONTROL2_HOP0}, {HOP6, CONTROL2_HOP6}, {HOP7, CONTROL2_HOP7}}));
    const Data cemi = request(length, CONTROL1_PRIORITY_LOW, CONTROL2_GROUP | control2Hop);
    Data telegram(TELEGRAM_BUFFER);
    Data confirmation(CEMI_MAX_LENGTH);

    CemiFrame::telegramFromRequest(telegram.data(), cemi.data(), OWN_ADDRESS);
    REQUIRE(hopCount(telegram.data()) == hopCountReq);
    REQUIRE(isGroupAddress(telegram.data()));

    // The L_Data.con shows the hop count sent to the bus
    CemiFrame::confirmationFromTelegram(confirmation.data(), telegram.data());
    REQUIRE(confirmation[CEMI_CONTROL2] == (CONTROL2_GROUP | control2Hop));
}

TEST_CASE("An L_Data.req to an individual address keeps AT 0", "[CemiFrame]")
{
    const uint8_t length = GENERATE(STANDARD_APDU_MAX, EXTENDED_APDU_MIN);
    const Data cemi =
        request(length, CONTROL1_PRIORITY_LOW, CONTROL2_INDIVIDUAL | CONTROL2_HOP7, {}, INDIVIDUAL_ADDRESS);
    Data telegram(TELEGRAM_BUFFER);

    CemiFrame::telegramFromRequest(telegram.data(), cemi.data(), OWN_ADDRESS);
    REQUIRE_FALSE(isGroupAddress(telegram.data()));
    REQUIRE(destinationAddress(telegram.data()) == INDIVIDUAL_ADDRESS);
    REQUIRE(hopCount(telegram.data()) == HOP7);
}

// KNX Spec. 3.0 3/6/3 4.1.5.2.3 p.75: the cEMI server may correct FT 0 with a short APDU to a standard frame
TEST_CASE("The frame format of an L_Data.req follows the APDU length, not the FT flag", "[CemiFrame]")
{
    const Data shortExtended = request(STANDARD_APDU_MAX, CONTROL1_PRIORITY_LOW, CONTROL2_GROUP | CONTROL2_HOP6);
    const Data longStandard =
        request(EXTENDED_APDU_MIN, CONTROL1_STANDARD | CONTROL1_PRIORITY_LOW, CONTROL2_GROUP | CONTROL2_HOP6);
    Data telegram(TELEGRAM_BUFFER);

    CemiFrame::telegramFromRequest(telegram.data(), shortExtended.data(), OWN_ADDRESS);
    REQUIRE(frameType(telegram.data()) == FRAME_STANDARD);
    CemiFrame::telegramFromRequest(telegram.data(), longStandard.data(), OWN_ADDRESS);
    REQUIRE(frameType(telegram.data()) == FRAME_EXTENDED);
}

TEST_CASE("The L_Data.con shows the frame type sent to the bus", "[CemiFrame]")
{
    const Data standard =
        request(STANDARD_APDU_MAX, CONTROL1_STANDARD | CONTROL1_PRIORITY_LOW, CONTROL2_GROUP | CONTROL2_HOP6);
    const Data extended = request(FT_APDU_MAX, CONTROL1_PRIORITY_LOW, CONTROL2_GROUP | CONTROL2_HOP6);
    Data telegram(TELEGRAM_BUFFER);
    Data confirmation(CEMI_MAX_LENGTH);

    CemiFrame::telegramFromRequest(telegram.data(), standard.data(), OWN_ADDRESS);
    uint8_t length = CemiFrame::confirmationFromTelegram(confirmation.data(), telegram.data());
    REQUIRE(length == CEMI_HEADER + STANDARD_APDU_MAX);
    REQUIRE(confirmation[CEMI_MESSAGE_CODE] == L_DATA_CON);
    REQUIRE(confirmation[CEMI_CONTROL1] ==
            (CONTROL1_STANDARD | CONTROL1_NOT_REPEATED | CONTROL1_BROADCAST | CONTROL1_PRIORITY_LOW));
    REQUIRE((confirmation[CEMI_CONTROL2] & CONTROL2_EFF_Msk) == 0);
    REQUIRE(confirmation[CEMI_SOURCE] == highByte(OWN_ADDRESS));
    REQUIRE(confirmation[CEMI_SOURCE + 1] == lowByte(OWN_ADDRESS));

    CemiFrame::telegramFromRequest(telegram.data(), extended.data(), OWN_ADDRESS);
    length = CemiFrame::confirmationFromTelegram(confirmation.data(), telegram.data());
    REQUIRE(length == CEMI_HEADER + FT_APDU_MAX);
    REQUIRE(confirmation[CEMI_CONTROL1] == (CONTROL1_NOT_REPEATED | CONTROL1_BROADCAST | CONTROL1_PRIORITY_LOW));
    REQUIRE((confirmation[CEMI_CONTROL2] & CONTROL2_EFF_Msk) == 0);
    REQUIRE(confirmation[CEMI_LENGTH] == FT_APDU_MAX);
    REQUIRE(cemiNpdu(confirmation, length) == npdu(FT_APDU_MAX));
}

// Additional information type 06h, extended relative timestamp with 2 octets, KNX Spec. 3.0 3/6/3 4.1.4.3.3 p.64
TEST_CASE("The additional information of an L_Data.req is skipped", "[CemiFrame]")
{
    const Data addInfo { 0x06, 0x02, 0x12, 0x34 };
    const Data cemi = request(EXTENDED_APDU_MIN, CONTROL1_PRIORITY_LOW, CONTROL2_GROUP | CONTROL2_HOP6, addInfo);
    Data telegram(TELEGRAM_BUFFER);
    Data confirmation(CEMI_MAX_LENGTH);

    REQUIRE(CemiFrame::isValidRequest(cemi.data(), cemi.size()));
    const uint16_t length = CemiFrame::telegramFromRequest(telegram.data(), cemi.data(), OWN_ADDRESS);
    REQUIRE(length == EXTENDED_HEADER + EXTENDED_APDU_MIN);
    REQUIRE(destinationAddress(telegram.data()) == GROUP_ADDRESS);
    REQUIRE(telegramNpdu(telegram, length) == npdu(EXTENDED_APDU_MIN));

    const uint8_t confirmationLength = CemiFrame::confirmationFromTelegram(confirmation.data(), telegram.data());
    REQUIRE(confirmationLength == CEMI_HEADER + EXTENDED_APDU_MIN);
    REQUIRE(confirmation[CEMI_ADD_INFO_LENGTH] == 0);
}

TEST_CASE("An L_Data.req for an LTE frame is not sent and confirmed negatively", "[CemiFrame]")
{
    const Data cemi =
        request(EXTENDED_APDU_MIN, CONTROL1_PRIORITY_LOW, CONTROL2_GROUP | CONTROL2_HOP6 | CONTROL2_EFF_LTE);
    Data confirmation(CEMI_MAX_LENGTH);

    REQUIRE_FALSE(CemiFrame::isValidRequest(cemi.data(), cemi.size()));
    const uint8_t length = CemiFrame::negativeConfirmation(confirmation.data(), cemi.data(), cemi.size());
    REQUIRE(length == CEMI_HEADER + EXTENDED_APDU_MIN);
    REQUIRE(confirmation[CEMI_MESSAGE_CODE] == L_DATA_CON);
    REQUIRE((confirmation[CEMI_CONTROL1] & CONTROL1_ERROR) == CONTROL1_ERROR);
}

TEST_CASE("An L_Data.req whose length field does not match is ignored", "[CemiFrame]")
{
    Data cemi = request(EXTENDED_APDU_MIN, CONTROL1_PRIORITY_LOW, CONTROL2_GROUP | CONTROL2_HOP6);
    cemi.pop_back();
    Data confirmation(CEMI_MAX_LENGTH);

    REQUIRE_FALSE(CemiFrame::isValidRequest(cemi.data(), cemi.size()));
    REQUIRE(CemiFrame::negativeConfirmation(confirmation.data(), cemi.data(), cemi.size()) == 0);
}

TEST_CASE("The priority of an L_Data.req goes into the telegram and the L_Data.con", "[CemiFrame]")
{
    // Priority in bits 3..2 of Ctrl1: 00b system, 01b normal, 10b urgent, 11b low (KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.77);
    // the same coding in the control field of the telegram (3/2/2 2.2.2 p.26): sblib PRIORITY_SYSTEM, PRIORITY_HIGH,
    // PRIORITY_ALARM
    const uint8_t length = GENERATE(STANDARD_APDU_MAX, EXTENDED_APDU_MIN);
    const auto [control1Priority, telegramPriority] = GENERATE(table<uint8_t, KNXPriority>(
        {{CONTROL1_PRIORITY_SYSTEM, PRIORITY_SYSTEM}, {CONTROL1_PRIORITY_URGENT, PRIORITY_ALARM},
         {CONTROL1_PRIORITY_NORMAL, PRIORITY_HIGH}}));
    uint8_t control1FrameType = 0;
    if (length == STANDARD_APDU_MAX)
    {
        control1FrameType = CONTROL1_STANDARD;
    }
    const Data cemi = request(length, control1FrameType | control1Priority, CONTROL2_GROUP | CONTROL2_HOP6);
    Data telegram(TELEGRAM_BUFFER);
    Data confirmation(CEMI_MAX_LENGTH);

    CemiFrame::telegramFromRequest(telegram.data(), cemi.data(), OWN_ADDRESS);
    REQUIRE(priority(telegram.data()) == telegramPriority);

    CemiFrame::confirmationFromTelegram(confirmation.data(), telegram.data());
    REQUIRE(confirmation[CEMI_CONTROL1] ==
            (control1FrameType | CONTROL1_NOT_REPEATED | CONTROL1_BROADCAST | control1Priority));
}

TEST_CASE("The priority and the repeat flag of a frame from the bus go into Ctrl1", "[CemiFrame]")
{
    // A repeated frame has the repeat flag cleared (KNX Spec. 3.0 3/2/2 2.2.2 p.27), Ctrl1 of the L_Data.ind then has
    // R 0 (3/6/3 4.1.5.3.2 p.77); priority coding as above
    const uint8_t apduLength = GENERATE(STANDARD_APDU_MAX, EXTENDED_APDU_MIN);
    const auto [telegramPriority, control1Priority] = GENERATE(table<KNXPriority, uint8_t>(
        {{PRIORITY_SYSTEM, CONTROL1_PRIORITY_SYSTEM}, {PRIORITY_ALARM, CONTROL1_PRIORITY_URGENT},
         {PRIORITY_HIGH, CONTROL1_PRIORITY_NORMAL}}));
    const bool repeated = GENERATE(true, false);
    const Data telegram = busTelegram(apduLength, HOP6, true, GROUP_ADDRESS, telegramPriority, repeated);
    CemiFrame cemiFrame;
    Data cemi(CEMI_MAX_LENGTH);

    REQUIRE(cemiFrame.indicationFromTelegram(cemi.data(), telegram.data(), telegram.size()) ==
            CEMI_HEADER + apduLength);
    uint8_t expected = CONTROL1_BROADCAST | control1Priority;
    if (apduLength == STANDARD_APDU_MAX)
    {
        expected |= CONTROL1_STANDARD;
    }
    if (!repeated)
    {
        expected |= CONTROL1_NOT_REPEATED;
    }
    REQUIRE(cemi[CEMI_CONTROL1] == expected);
}

// Local device management, KNX Spec. 3.0 3/6/3 4.1.7.3.1 p.105: MC, IOT (2), OI, PID, NoE/SIx (2), data
namespace
{

// Message codes, KNX Spec. 3.0 3/6/3 4.1.7 p.104ff, Table 1 p.11f
constexpr uint8_t M_PROP_READ_REQ = 0xfc;
constexpr uint8_t M_PROP_READ_CON = 0xfb;
constexpr uint8_t M_PROP_WRITE_REQ = 0xf6;
constexpr uint8_t M_PROP_WRITE_CON = 0xf5;
constexpr uint8_t M_RESET_REQ = 0xf1;
constexpr uint8_t M_RESET_IND = 0xf0;
constexpr uint8_t PEI_IDENTIFY_REQ = 0xa7; //!< EMI2 only, not a cEMI message, KNX Spec. 3.0 3/6/3 Table 1 p.11

constexpr uint8_t PROP_ELEMENTS = 5;                //!< Number of elements (bits 4..7), start index high
constexpr uint8_t PROP_DATA = 7;                    //!< Data or error code
constexpr uint8_t CEMI_SERVER_OBJECT = 8;           //!< Object type, KNX Spec. 3.0 3/7/3 2.2 Table 1 p.6
constexpr uint8_t FIRST_INSTANCE = 1;               //!< Object instance 1, KNX Spec. 3.0 3/6/3 4.1.7.3.1 p.105
constexpr uint8_t PID_COMM_MODE = 52;               //!< KNX Spec. 3.0 3/6/3 4.2.2.4.1 Table 16 p.115
constexpr uint8_t PID_MEDIUM_TYPE = 51;             //!< KNX Spec. 3.0 3/6/3 4.2.2.4.1 Table 16 p.115
constexpr uint8_t ONE_ELEMENT_START_HIGH = 0x10;    //!< NoE 1 (bits 4..7), start index high 0
constexpr uint8_t START_INDEX_LOW1 = 0x01;          //!< Start index low 1
constexpr uint8_t COMM_MODE_DATA_LINK_LAYER = 0x00; //!< KNX Spec. 3.0 3/6/3 4.2.2.4.2 Table 17 p.116
constexpr uint8_t COMM_MODE_BUSMONITOR = 0x01;      //!< KNX Spec. 3.0 3/6/3 4.2.2.4.2 Table 17 p.116
constexpr uint8_t ERROR_OUT_OF_RANGE = 0x01;        //!< KNX Spec. 3.0 3/6/3 4.1.7.3.7.2 Table 14 p.108
constexpr uint8_t ERROR_VOID_DP = 0x07;             //!< KNX Spec. 3.0 3/6/3 4.1.7.3.7.2 Table 14 p.108
constexpr uint8_t M_RESET_IND_LENGTH = 1;           //!< Only the message code, KNX Spec. 3.0 3/6/3 4.1.7.5 p.111
constexpr uint8_t ONE_VALUE = 1;                    //!< One octet of data or one error code behind the header

Data property(const uint8_t messageCode, const uint8_t pid)
{
    return Data { messageCode, 0, CEMI_SERVER_OBJECT, FIRST_INSTANCE, pid, ONE_ELEMENT_START_HIGH, START_INDEX_LOW1 };
}

} // namespace

TEST_CASE("M_Reset.req is answered with M_Reset.ind", "[CemiFrame]")
{
    const Data cemi { M_RESET_REQ };
    Data response(CEMI_MAX_LENGTH);

    REQUIRE(CemiFrame::managementResponse(response.data(), cemi.data(), cemi.size()) == M_RESET_IND_LENGTH);
    REQUIRE(response[CEMI_MESSAGE_CODE] == M_RESET_IND);
}

TEST_CASE("PID_COMM_MODE of the cEMI server object is Data Link Layer", "[CemiFrame]")
{
    Data response(CEMI_MAX_LENGTH);

    const Data read = property(M_PROP_READ_REQ, PID_COMM_MODE);
    REQUIRE(CemiFrame::managementResponse(response.data(), read.data(), read.size()) == PROP_DATA + ONE_VALUE);
    REQUIRE(response[CEMI_MESSAGE_CODE] == M_PROP_READ_CON);
    REQUIRE(response[PROP_ELEMENTS] == ONE_ELEMENT_START_HIGH);
    REQUIRE(response[PROP_DATA] == COMM_MODE_DATA_LINK_LAYER);

    Data write = property(M_PROP_WRITE_REQ, PID_COMM_MODE);
    write.push_back(COMM_MODE_DATA_LINK_LAYER);
    REQUIRE(CemiFrame::managementResponse(response.data(), write.data(), write.size()) == PROP_DATA);
    REQUIRE(response[CEMI_MESSAGE_CODE] == M_PROP_WRITE_CON);
    REQUIRE(response[PROP_ELEMENTS] == ONE_ELEMENT_START_HIGH);

    write.back() = COMM_MODE_BUSMONITOR;
    REQUIRE(CemiFrame::managementResponse(response.data(), write.data(), write.size()) == PROP_DATA + ONE_VALUE);
    REQUIRE(response[PROP_ELEMENTS] == 0);
    REQUIRE(response[PROP_DATA] == ERROR_OUT_OF_RANGE);
}

TEST_CASE("Other properties and unknown messages are answered negatively or ignored", "[CemiFrame]")
{
    Data response(CEMI_MAX_LENGTH);

    const Data read = property(M_PROP_READ_REQ, PID_MEDIUM_TYPE);
    REQUIRE(CemiFrame::managementResponse(response.data(), read.data(), read.size()) == PROP_DATA + ONE_VALUE);
    REQUIRE(response[CEMI_MESSAGE_CODE] == M_PROP_READ_CON);
    REQUIRE(response[PROP_ELEMENTS] == 0);
    REQUIRE(response[PROP_DATA] == ERROR_VOID_DP);

    // KNX Spec. 3.0 3/6/3 4.1.3.3 p.60: unknown messages are ignored
    const Data unknown { PEI_IDENTIFY_REQ };
    REQUIRE(CemiFrame::managementResponse(response.data(), unknown.data(), unknown.size()) == 0);
}
