/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <cemi_frame.h>

#include <sblib/eib/knx_lpdu.h>

#include <catch.hpp>

#include <vector>

namespace
{

using Data = std::vector<uint8_t>;

// Octets of a cEMI L_Data message without additional information, KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.76
constexpr uint8_t CemiMessageCode = 0;        //!< MC
constexpr uint8_t CemiAddInfoLength = 1;      //!< AddIL
constexpr uint8_t CemiControl1 = 2;           //!< Ctrl1
constexpr uint8_t CemiControl2 = 3;           //!< Ctrl2
constexpr uint8_t CemiSource = 4;             //!< SAH, SAL
constexpr uint8_t CemiDestination = 6;        //!< DAH, DAL
constexpr uint8_t CemiLength = 8;             //!< L: octets after the TPCI octet
constexpr uint8_t CemiTpci = 9;               //!< TPCI, followed by the APDU
constexpr uint8_t CemiHeader = 10;            //!< Octets up to and including the TPCI octet

// Message codes, KNX Spec. 3.0 3/6/3 4.1.5.3.3 p.78, 4.1.5.3.4 p.80, 4.1.5.3.5 p.81, 4.1.7 p.105ff
constexpr uint8_t LDataReq = 0x11;
constexpr uint8_t LDataCon = 0x2e;
constexpr uint8_t LDataInd = 0x29;
constexpr uint8_t MPropReadReq = 0xfc;
constexpr uint8_t MPropReadCon = 0xfb;
constexpr uint8_t MPropWriteReq = 0xf6;
constexpr uint8_t MPropWriteCon = 0xf5;
constexpr uint8_t MResetReq = 0xf1;
constexpr uint8_t MResetInd = 0xf0;
constexpr uint8_t PeiIdentifyReq = 0xa7;      //!< EMI2 only, not a cEMI message, KNX Spec. 3.0 3/6/3 Table 1 p.11

// Control field 1, KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.76f
constexpr uint8_t Control1Standard = 0x80;    //!< FT 1: standard frame
constexpr uint8_t Control1NotRepeated = 0x20; //!< R 1: not repeated
constexpr uint8_t Control1Broadcast = 0x10;   //!< SB 1: broadcast
constexpr uint8_t Control1PriorityLow = 0x0c; //!< P: low priority (3 in bits 2..3)
constexpr uint8_t Control1Error = 0x01;       //!< C: error in L_Data.con
// Control field 2, KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.77
constexpr uint8_t Control2Group = 0x80;       //!< AT 1: group address
constexpr uint8_t Control2Hop6 = 0x60;        //!< Hop count 6 in bits 4..6
constexpr uint8_t Control2EffMask = 0x0f;     //!< EFF in bits 0..3
constexpr uint8_t Control2EffLte = 0x04;      //!< EFF 01xxb: LTE frame

// Lengths, KNX Spec. 3.0 3/2/2 2.2.4, 2.2.5 and 3/6/3 4.1.5.3.2
constexpr uint8_t StandardApduMax = 15;       //!< Longest APDU of a standard frame
constexpr uint8_t ExtendedApduMin = 16;       //!< Shortest APDU that needs an extended frame
constexpr uint8_t FtApduMax = 244;            //!< FT1.2 length 255 - control field 1 - cEMI header 10
constexpr uint8_t StandardHeader = 7;         //!< Standard frame up to and including the TPCI octet
constexpr uint8_t ExtendedHeader = 8;         //!< Extended frame up to and including the TPCI octet
constexpr uint16_t TelegramBuffer = ExtendedHeader + 254 + 1; //!< Telegram buffer of the sblib with an APDU of 254

constexpr uint16_t Sender = 0x110a;           //!< 1.1.10
constexpr uint16_t OwnAddress = 0x11fe;       //!< 1.1.254, FT_OWN_KNX_ADDRESS in config.h:21
constexpr uint16_t GroupAddress = 0x0a03;     //!< 1/2/3
constexpr uint8_t Hop6 = 6;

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

/** A telegram from the bus: low priority, not repeated, group address, hop count 6, built by the sblib */
Data busTelegram(const uint8_t apduLength, const bool extended)
{
    Data telegram(TelegramBuffer);
    uint8_t tpciIndex;
    if (extended)
    {
        tpciIndex = lpduInitExtendedFrame(telegram.data(), PRIORITY_LOW, Sender, GroupAddress, true, Hop6, apduLength);
    }
    else
    {
        tpciIndex = lpduInitStandardFrame(telegram.data(), PRIORITY_LOW, Sender, GroupAddress, true, Hop6, apduLength);
    }
    const Data data = npdu(apduLength);
    std::copy(data.begin(), data.end(), telegram.begin() + tpciIndex);
    telegram.resize(tpciIndex + data.size());
    return telegram;
}

/** An L_Data.req from the cEMI client, low priority, group address, hop count 6 */
Data request(const uint8_t apduLength, const uint8_t control1, const uint8_t control2, const Data& addInfo = {})
{
    Data cemi { LDataReq, static_cast<uint8_t>(addInfo.size()) };
    cemi.insert(cemi.end(), addInfo.begin(), addInfo.end());
    const Data service { control1, control2, 0, 0, GroupAddress >> 8, GroupAddress & 0xff, apduLength };
    cemi.insert(cemi.end(), service.begin(), service.end());
    const Data data = npdu(apduLength);
    cemi.insert(cemi.end(), data.begin(), data.end());
    return cemi;
}

/** The NPDU (TPCI and APDU) of a cEMI L_Data message without additional information */
Data cemiNpdu(const Data& cemi, const uint8_t length)
{
    return Data(cemi.begin() + CemiTpci, cemi.begin() + length);
}

/** The NPDU of a telegram */
Data telegramNpdu(const Data& telegram, const uint16_t length)
{
    return Data(telegram.begin() + lpduTpciIndex(telegram.data()), telegram.begin() + length);
}

} // namespace

TEST_CASE("A standard frame from the bus becomes an L_Data.ind", "[CemiFrame]")
{
    const Data telegram = busTelegram(StandardApduMax, false);
    CemiFrame cemiFrame;
    Data cemi(CEMI_MAX_LENGTH);

    const uint8_t length = cemiFrame.indicationFromTelegram(cemi.data(), telegram.data(), telegram.size());

    REQUIRE(telegram.size() == static_cast<size_t>(StandardHeader + StandardApduMax));
    REQUIRE(length == CemiHeader + StandardApduMax);
    REQUIRE(cemi[CemiMessageCode] == LDataInd);
    REQUIRE(cemi[CemiAddInfoLength] == 0);
    REQUIRE(cemi[CemiControl1] == (Control1Standard | Control1NotRepeated | Control1Broadcast | Control1PriorityLow));
    REQUIRE(cemi[CemiControl2] == (Control2Group | Control2Hop6));
    REQUIRE(cemi[CemiSource] == Sender >> 8);
    REQUIRE(cemi[CemiSource + 1] == (Sender & 0xff));
    REQUIRE(cemi[CemiDestination] == GroupAddress >> 8);
    REQUIRE(cemi[CemiDestination + 1] == (GroupAddress & 0xff));
    REQUIRE(cemi[CemiLength] == StandardApduMax);
    REQUIRE(cemiNpdu(cemi, length) == npdu(StandardApduMax));
    REQUIRE(cemiFrame.discardedTelegrams() == 0);
}

TEST_CASE("An extended frame from the bus becomes an L_Data.ind with FT 0 and EFF 0", "[CemiFrame]")
{
    const uint8_t apduLength = GENERATE(ExtendedApduMin, FtApduMax);
    const Data telegram = busTelegram(apduLength, true);
    CemiFrame cemiFrame;
    Data cemi(CEMI_MAX_LENGTH);

    const uint8_t length = cemiFrame.indicationFromTelegram(cemi.data(), telegram.data(), telegram.size());

    REQUIRE(telegram.size() == static_cast<size_t>(ExtendedHeader + apduLength));
    REQUIRE(length == CemiHeader + apduLength);
    REQUIRE(cemi[CemiMessageCode] == LDataInd);
    REQUIRE(cemi[CemiControl1] == (Control1NotRepeated | Control1Broadcast | Control1PriorityLow));
    REQUIRE(cemi[CemiControl2] == (Control2Group | Control2Hop6));
    REQUIRE(cemi[CemiSource] == Sender >> 8);
    REQUIRE(cemi[CemiSource + 1] == (Sender & 0xff));
    REQUIRE(cemi[CemiDestination] == GroupAddress >> 8);
    REQUIRE(cemi[CemiDestination + 1] == (GroupAddress & 0xff));
    REQUIRE(cemi[CemiLength] == apduLength);
    REQUIRE(cemiNpdu(cemi, length) == npdu(apduLength));
}

TEST_CASE("A frame from the bus that does not fit into a FT1.2 frame is discarded and counted", "[CemiFrame]")
{
    const Data tooLong = busTelegram(FtApduMax + 1, true);
    const Data longest = busTelegram(FtApduMax, true);
    CemiFrame cemiFrame;
    Data cemi(CEMI_MAX_LENGTH);

    REQUIRE(cemiFrame.indicationFromTelegram(cemi.data(), tooLong.data(), tooLong.size()) == 0);
    REQUIRE(cemiFrame.discardedTelegrams() == 1);
    REQUIRE(cemiFrame.indicationFromTelegram(cemi.data(), longest.data(), longest.size()) == CemiHeader + FtApduMax);
    REQUIRE(cemiFrame.discardedTelegrams() == 1);
}

TEST_CASE("An L_Data.req with an APDU of 15 octets becomes a standard frame", "[CemiFrame]")
{
    const Data cemi = request(StandardApduMax, Control1Standard | Control1PriorityLow, Control2Group | Control2Hop6);
    Data telegram(TelegramBuffer);

    REQUIRE(CemiFrame::isValidRequest(cemi.data(), cemi.size()));
    const uint16_t length = CemiFrame::telegramFromRequest(telegram.data(), cemi.data(), OwnAddress);

    REQUIRE(length == StandardHeader + StandardApduMax);
    REQUIRE_FALSE(isExtendedFrame(telegram.data()));
    REQUIRE(((telegram[0] & LPDU_PRIORITY_Msk) >> LPDU_PRIORITY_Pos) == PRIORITY_LOW);
    REQUIRE(lpduSenderAddress(telegram.data()) == OwnAddress);
    REQUIRE(lpduDestinationAddress(telegram.data()) == GroupAddress);
    REQUIRE(lpduIsGroupAddress(telegram.data()));
    REQUIRE(lpduHopCount(telegram.data()) == Hop6);
    REQUIRE(lpduApduLength(telegram.data()) == StandardApduMax);
    REQUIRE(telegramNpdu(telegram, length) == npdu(StandardApduMax));
}

TEST_CASE("An L_Data.req with a longer APDU becomes an extended frame with EFF 0", "[CemiFrame]")
{
    const uint8_t apduLength = GENERATE(ExtendedApduMin, FtApduMax);
    const Data cemi = request(apduLength, Control1PriorityLow, Control2Group | Control2Hop6);
    Data telegram(TelegramBuffer);

    REQUIRE(CemiFrame::isValidRequest(cemi.data(), cemi.size()));
    const uint16_t length = CemiFrame::telegramFromRequest(telegram.data(), cemi.data(), OwnAddress);

    REQUIRE(length == ExtendedHeader + apduLength);
    REQUIRE(isExtendedFrame(telegram.data()));
    REQUIRE(lpduExtendedFrameFormat(telegram.data()) == 0);
    REQUIRE(((telegram[0] & LPDU_PRIORITY_Msk) >> LPDU_PRIORITY_Pos) == PRIORITY_LOW);
    REQUIRE(lpduSenderAddress(telegram.data()) == OwnAddress);
    REQUIRE(lpduDestinationAddress(telegram.data()) == GroupAddress);
    REQUIRE(lpduIsGroupAddress(telegram.data()));
    REQUIRE(lpduHopCount(telegram.data()) == Hop6);
    REQUIRE(lpduApduLength(telegram.data()) == apduLength);
    REQUIRE(telegramNpdu(telegram, length) == npdu(apduLength));
}

// KNX Spec. 3.0 3/6/3 4.1.5.2.3 p.75: the cEMI server may correct FT 0 with a short APDU to a standard frame
TEST_CASE("The frame format of an L_Data.req follows the APDU length, not the FT flag", "[CemiFrame]")
{
    const Data shortExtended = request(StandardApduMax, Control1PriorityLow, Control2Group | Control2Hop6);
    const Data longStandard =
        request(ExtendedApduMin, Control1Standard | Control1PriorityLow, Control2Group | Control2Hop6);
    Data telegram(TelegramBuffer);

    CemiFrame::telegramFromRequest(telegram.data(), shortExtended.data(), OwnAddress);
    REQUIRE_FALSE(isExtendedFrame(telegram.data()));
    CemiFrame::telegramFromRequest(telegram.data(), longStandard.data(), OwnAddress);
    REQUIRE(isExtendedFrame(telegram.data()));
}

TEST_CASE("The L_Data.con shows the frame type sent to the bus", "[CemiFrame]")
{
    const Data standard =
        request(StandardApduMax, Control1Standard | Control1PriorityLow, Control2Group | Control2Hop6);
    const Data extended = request(FtApduMax, Control1PriorityLow, Control2Group | Control2Hop6);
    Data telegram(TelegramBuffer);
    Data confirmation(CEMI_MAX_LENGTH);

    CemiFrame::telegramFromRequest(telegram.data(), standard.data(), OwnAddress);
    uint8_t length = CemiFrame::confirmationFromTelegram(confirmation.data(), telegram.data(), false);
    REQUIRE(length == CemiHeader + StandardApduMax);
    REQUIRE(confirmation[CemiMessageCode] == LDataCon);
    REQUIRE(confirmation[CemiControl1] ==
            (Control1Standard | Control1NotRepeated | Control1Broadcast | Control1PriorityLow));
    REQUIRE((confirmation[CemiControl2] & Control2EffMask) == 0);
    REQUIRE(confirmation[CemiSource] == OwnAddress >> 8);
    REQUIRE(confirmation[CemiSource + 1] == (OwnAddress & 0xff));

    CemiFrame::telegramFromRequest(telegram.data(), extended.data(), OwnAddress);
    length = CemiFrame::confirmationFromTelegram(confirmation.data(), telegram.data(), false);
    REQUIRE(length == CemiHeader + FtApduMax);
    REQUIRE(confirmation[CemiControl1] == (Control1NotRepeated | Control1Broadcast | Control1PriorityLow));
    REQUIRE((confirmation[CemiControl2] & Control2EffMask) == 0);
    REQUIRE(confirmation[CemiLength] == FtApduMax);
    REQUIRE(cemiNpdu(confirmation, length) == npdu(FtApduMax));
}

// Additional information type 06h, extended relative timestamp with 2 octets, KNX Spec. 3.0 3/6/3 4.1.4.3.3 p.64
TEST_CASE("The additional information of an L_Data.req is skipped", "[CemiFrame]")
{
    const Data addInfo { 0x06, 0x02, 0x12, 0x34 };
    const Data cemi = request(ExtendedApduMin, Control1PriorityLow, Control2Group | Control2Hop6, addInfo);
    Data telegram(TelegramBuffer);
    Data confirmation(CEMI_MAX_LENGTH);

    REQUIRE(CemiFrame::isValidRequest(cemi.data(), cemi.size()));
    const uint16_t length = CemiFrame::telegramFromRequest(telegram.data(), cemi.data(), OwnAddress);
    REQUIRE(length == ExtendedHeader + ExtendedApduMin);
    REQUIRE(lpduDestinationAddress(telegram.data()) == GroupAddress);
    REQUIRE(telegramNpdu(telegram, length) == npdu(ExtendedApduMin));

    const uint8_t confirmationLength = CemiFrame::confirmationFromTelegram(confirmation.data(), telegram.data(), false);
    REQUIRE(confirmationLength == CemiHeader + ExtendedApduMin);
    REQUIRE(confirmation[CemiAddInfoLength] == 0);
}

TEST_CASE("An L_Data.req for an LTE frame is not sent and confirmed negatively", "[CemiFrame]")
{
    const Data cemi = request(ExtendedApduMin, Control1PriorityLow, Control2Group | Control2Hop6 | Control2EffLte);
    Data confirmation(CEMI_MAX_LENGTH);

    REQUIRE_FALSE(CemiFrame::isValidRequest(cemi.data(), cemi.size()));
    const uint8_t length = CemiFrame::negativeConfirmation(confirmation.data(), cemi.data(), cemi.size());
    REQUIRE(length == CemiHeader + ExtendedApduMin);
    REQUIRE(confirmation[CemiMessageCode] == LDataCon);
    REQUIRE((confirmation[CemiControl1] & Control1Error) == Control1Error);
}

TEST_CASE("An L_Data.req whose length field does not match is ignored", "[CemiFrame]")
{
    Data cemi = request(ExtendedApduMin, Control1PriorityLow, Control2Group | Control2Hop6);
    cemi.pop_back();
    Data confirmation(CEMI_MAX_LENGTH);

    REQUIRE_FALSE(CemiFrame::isValidRequest(cemi.data(), cemi.size()));
    REQUIRE(CemiFrame::negativeConfirmation(confirmation.data(), cemi.data(), cemi.size()) == 0);
}

// Local device management, KNX Spec. 3.0 3/6/3 4.1.7.3.1 p.105: MC, IOT (2), OI, PID, NoE/SIx (2), data
namespace
{

constexpr uint8_t PropElements = 5;           //!< Number of elements (bits 4..7), start index high
constexpr uint8_t PropData = 7;               //!< Data or error code
constexpr uint8_t CemiServerObject = 8;       //!< Object type, KNX Spec. 3.0 3/7/3 2.2 Table 1 p.6
constexpr uint8_t PidCommMode = 52;           //!< KNX Spec. 3.0 3/6/3 4.2.2.4.1 Table 16 p.115
constexpr uint8_t PidMediumType = 51;         //!< KNX Spec. 3.0 3/6/3 4.2.2.4.1 Table 16 p.115
constexpr uint8_t OneElementStartHigh = 0x10;  //!< NoE 1 (bits 4..7), start index high 0
constexpr uint8_t StartIndexLow1 = 0x01;      //!< Start index low 1
constexpr uint8_t DataLinkLayer = 0x00;       //!< KNX Spec. 3.0 3/6/3 4.2.2.4.2 Table 17 p.116
constexpr uint8_t Busmonitor = 0x01;          //!< KNX Spec. 3.0 3/6/3 4.2.2.4.2 Table 17 p.116
constexpr uint8_t ErrorOutOfRange = 0x01;     //!< KNX Spec. 3.0 3/6/3 4.1.7.3.7.2 Table 14 p.108
constexpr uint8_t ErrorVoidDp = 0x07;         //!< KNX Spec. 3.0 3/6/3 4.1.7.3.7.2 Table 14 p.108

Data property(const uint8_t messageCode, const uint8_t pid)
{
    return Data { messageCode, 0, CemiServerObject, 1, pid, OneElementStartHigh, StartIndexLow1 };
}

} // namespace

TEST_CASE("M_Reset.req is answered with M_Reset.ind", "[CemiFrame]")
{
    const Data cemi { MResetReq };
    Data response(CEMI_MAX_LENGTH);

    REQUIRE(CemiFrame::managementResponse(response.data(), cemi.data(), cemi.size()) == 1);
    REQUIRE(response[CemiMessageCode] == MResetInd);
}

TEST_CASE("PID_COMM_MODE of the cEMI server object is Data Link Layer", "[CemiFrame]")
{
    Data response(CEMI_MAX_LENGTH);

    const Data read = property(MPropReadReq, PidCommMode);
    REQUIRE(CemiFrame::managementResponse(response.data(), read.data(), read.size()) == PropData + 1);
    REQUIRE(response[CemiMessageCode] == MPropReadCon);
    REQUIRE(response[PropElements] == OneElementStartHigh);
    REQUIRE(response[PropData] == DataLinkLayer);

    Data write = property(MPropWriteReq, PidCommMode);
    write.push_back(DataLinkLayer);
    REQUIRE(CemiFrame::managementResponse(response.data(), write.data(), write.size()) == PropData);
    REQUIRE(response[CemiMessageCode] == MPropWriteCon);
    REQUIRE(response[PropElements] == OneElementStartHigh);

    write.back() = Busmonitor;
    REQUIRE(CemiFrame::managementResponse(response.data(), write.data(), write.size()) == PropData + 1);
    REQUIRE(response[PropElements] == 0);
    REQUIRE(response[PropData] == ErrorOutOfRange);
}

TEST_CASE("Other properties and unknown messages are answered negatively or ignored", "[CemiFrame]")
{
    Data response(CEMI_MAX_LENGTH);

    const Data read = property(MPropReadReq, PidMediumType);
    REQUIRE(CemiFrame::managementResponse(response.data(), read.data(), read.size()) == PropData + 1);
    REQUIRE(response[CemiMessageCode] == MPropReadCon);
    REQUIRE(response[PropElements] == 0);
    REQUIRE(response[PropData] == ErrorVoidDp);

    // KNX Spec. 3.0 3/6/3 4.1.3.3 p.60: unknown messages are ignored
    const Data unknown { PeiIdentifyReq };
    REQUIRE(CemiFrame::managementResponse(response.data(), unknown.data(), unknown.size()) == 0);
}
