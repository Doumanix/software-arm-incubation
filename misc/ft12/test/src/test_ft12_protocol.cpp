/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <ft12_protocol.h>
#include <sblib/eib/bcu_const.h>

#include <algorithm>
#include <iterator>

#include <catch.hpp>

namespace
{

// Control fields, KNX Spec. 3.0 3/6/2 6.4.4.2 p.25 (primary station) and 6.4.4.3 p.26 (secondary station)
constexpr uint8_t SendUdatFcb1ControlField = 0x73; //!< DIR 0, PRM 1, FCB 1, FCV 1, SEND_UDAT 03h
constexpr uint8_t SendUdatFcb0ControlField = 0x53; //!< DIR 0, PRM 1, FCB 0, FCV 1, SEND_UDAT 03h
constexpr uint8_t BauSendUdatControlField = 0xf3;  //!< DIR 1, PRM 1, FCB 1, FCV 1, SEND_UDAT 03h
constexpr uint8_t ReqStatusControlField = 0x49;    //!< DIR 0, PRM 1, FCB 0, FCV 0, REQ_STATUS 09h

// EMI 2 L_Data.req to the group address 0/0/100, A_GroupValue_Write with the value 1 (KNX Spec. 3.0 3/6/3 3.3.4.2
// p.21) in a FT1.2 variable frame: start, L, L, start, control field, user data, checksum, end (3/6/2 6.4.3.3.1 p.23)
constexpr uint8_t UserDataLength = 10; //!< L: control field and 9 octets of the L_Data.req
// Arithmetic sum modulo 256 of the control field and the user data: 73h + 11h + 0Ch + 64h + E1h + 81h = 256h
constexpr uint8_t CheckSum = 0x56;
constexpr uint8_t VariableFrame[VARIABLE_FRAME_HEADER_LENGTH + UserDataLength] = {
    FT_VARIABLE_START, UserDataLength, UserDataLength, FT_VARIABLE_START, SendUdatFcb1ControlField,
    0x11, 0x0c, 0x00, 0x00, 0x00, 0x64, 0xe1, 0x00, 0x81, CheckSum, FT_END};
constexpr uint8_t VariableFrameLength = sizeof(VariableFrame);
constexpr uint8_t CheckSumIndex = VariableFrameLength - 2; //!< The checksum is followed by the end octet
constexpr uint8_t SecondLengthIndex = 2;                   //!< start, L, L, start
constexpr uint8_t FixedCheckSumIndex = 2;                  //!< start, control field, checksum, end

// REQ_STATUS as fixed frame: start, control field, checksum (= control field), end (3/6/2 6.4.3.3.2 p.24)
constexpr uint8_t ReqStatusFrame[FIXED_FRAME_LENGTH] = {
    FT_FIXED_START, ReqStatusControlField, ReqStatusControlField, FT_END};

// FT1.2 user data lengths L of the frames, KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23
constexpr uint8_t LongestUserData = VARIABLE_FRAME_USER_DATA_LENGTH_MAX; //!< Longest frame, L 24
constexpr uint8_t ShortUserData = 15;               //!< A shorter frame that follows it
constexpr uint8_t ReadUserData = 14;                //!< L_Data.req or L_Data.con of an A_Memory_Read
constexpr uint8_t IndUserData = LongestUserData;    //!< A L_Data.ind that waits for its ACK
constexpr uint8_t NoFrameHeld = 0;                  //!< No frame waits for the end of the running service
constexpr bool NewFrame = false;                    //!< The received frame is not a repetition
constexpr bool Repetition = true;                   //!< The received frame repeats the last processed frame
constexpr uint8_t ReqCheckSum = 0x3d;               //!< Any checksum of a L_Data.req, its repetition repeats it
constexpr uint8_t FrameCountBitMask = 1 << 5;       //!< FCB in the control field, 3/6/2 6.4.4.2 p.25
// FCB of a L_Data.req with the control field 53h, 3/6/2 6.4.4.2 p.25
constexpr bool ReqFrameCountBit = false;

constexpr uint32_t BaudRate = 19200;        //!< FT12_BAUD_RATE in config.h
constexpr uint32_t ExchangeTimeoutMs = 54;  //!< ft12ExchangeTimeoutMs in app_main.cpp: 510 bits = 27 ms, twice
// ACK time-outs: frame of L + 6 octets with 11 bits each (start, 8 data, even parity, stop, 3/6/2 6.4.2 p.22) at
// 19200 baud, rounded up to full milliseconds, plus ExchangeTimeoutMs
constexpr uint32_t ReadAckTimeoutMs = 66;   //!< L 14: 20 x 11 bits = 220 bits = 11.5 ms -> 12 ms + 54 ms
constexpr uint32_t LongAckTimeoutMs = 72;   //!< L 24: 30 x 11 bits = 330 bits = 17.2 ms -> 18 ms + 54 ms

constexpr uint8_t DataFlowControlMask = 1 << 4;      //!< DFC in the control field of the secondary station
constexpr uint8_t StatusResponseControlField = 0x8b; //!< DIR 1, PRM 0, RES 0, DFC 0, RESPOND_STATUS 0Bh, 6.4.4.3 p.26
constexpr uint8_t SendResetControlField = 0x40;      //!< DIR 0, PRM 1, FCB 0, FCV 0, SEND_RESET 00h, 6.4.4.2 p.25

// PEI_Switch.req payloads: system status, redirections LL NL TLG TLC TLL AL MAN PEI USR res (3/6/3 3.1.4 p.15f,
// Figure 2). knxd (driver ft12) sends KnxdNormalMode and then KnxdLinkLayerMode ("Data Link Layer") when it opens the
// interface. NormalMode is "Normal Mode", BusmonitorMode is "Data Link Layer (Busmonitor mode)".
constexpr uint8_t KnxdNormalMode[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x1e, 0x12, 0x34, 0x56, 0x78, 0x9a };
constexpr uint8_t KnxdLinkLayerMode[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x00, 0x18, 0x34, 0x56, 0x78, 0x0a };
constexpr uint8_t NormalMode[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x00, 0x12, 0x34, 0x56, 0x78, 0x9a };
constexpr uint8_t BusmonitorMode[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x90, 0x18, 0x34, 0x56, 0x78, 0x0a };
// System status of KnxdNormalMode, also of BcuFt12::begin()
constexpr uint8_t KnxdSystemStatus = 0x1e;
// KnxdSystemStatus without the transport layer (04h), with the parity bit 80h (sblib bcu_const.h)
constexpr uint8_t LinkLayerSystemStatus = 0x9a;
constexpr uint8_t BusmonitorSystemStatus = 0x90; //!< 3/6/3 3.1.4 p.15f
constexpr uint8_t NoFrameWaiting = 0;               //!< ftFrameOutBufferLength after resetTx() in app_main.cpp
// FCB of the first frame after a reset, KNX Spec. 3.0 3/6/2 6.4.6 p.27; sendFrameCountBit in app_main.cpp
constexpr bool FirstFrameCountBit = true;

} // namespace

TEST_CASE("The control field is converted in both directions", "[ft12_protocol]")
{
    const uint8_t controlField = GENERATE(SendUdatFcb1ControlField, SendUdatFcb0ControlField, BauSendUdatControlField,
                                          ReqStatusControlField);
    REQUIRE(controlFieldToByte(controlFieldFromByte(controlField)) == controlField);

    const FtControlField bauSendUdat = controlFieldFromByte(BauSendUdatControlField);
    REQUIRE(bauSendUdat.fromBCUtoDevice);
    REQUIRE(bauSendUdat.isRequest);
    REQUIRE(bauSendUdat.frameCountBit);
    REQUIRE(bauSendUdat.frameCountBitValid);
    REQUIRE(bauSendUdat.functionCode == FC_SEND_UDAT);
}

TEST_CASE("A variable frame is checked by start, length, end and checksum", "[ft12_protocol]")
{
    REQUIRE(calcCheckSum(VariableFrame, UserDataLength) == CheckSum);
    REQUIRE(isValidVariableFrameHeader(VariableFrame, VariableFrameLength) == FtError::FT_NO_ERROR);

    uint8_t frame[VariableFrameLength];
    std::copy(std::begin(VariableFrame), std::end(VariableFrame), frame);
    frame[CheckSumIndex]++;
    REQUIRE(isValidVariableFrameHeader(frame, VariableFrameLength) == FtError::FT_INVALID_CHECKSUM);

    std::copy(std::begin(VariableFrame), std::end(VariableFrame), frame);
    frame[SecondLengthIndex]++;
    REQUIRE(isValidVariableFrameHeader(frame, VariableFrameLength) == FtError::FT_INVALID_LENGTH);

    REQUIRE(isValidVariableFrameHeader(VariableFrame, VariableFrameLength - 1) == FtError::FT_INVALID_END);
}

TEST_CASE("A fixed frame is checked by start, end and checksum", "[ft12_protocol]")
{
    REQUIRE(isValidFixedFrameHeader(ReqStatusFrame, FIXED_FRAME_LENGTH) == FtError::FT_NO_ERROR);
    REQUIRE(isValidFixedFrameHeader(ReqStatusFrame, FIXED_FRAME_LENGTH - 1) == FtError::FT_TOO_SHORT);

    uint8_t frame[FIXED_FRAME_LENGTH];
    std::copy(std::begin(ReqStatusFrame), std::end(ReqStatusFrame), frame);
    frame[FixedCheckSumIndex]++;
    REQUIRE(isValidFixedFrameHeader(frame, FIXED_FRAME_LENGTH) == FtError::FT_INVALID_CHECKSUM);
}

TEST_CASE("The ACK of a repeated frame does not alternate the frame count bit again", "[ft12_protocol]")
{
    constexpr uint8_t longFrame = VARIABLE_FRAME_HEADER_LENGTH + LongestUserData;
    constexpr uint8_t shortFrame = VARIABLE_FRAME_HEADER_LENGTH + ShortUserData;

    // The long frame was repeated with the same FCB, because its ACK came after the time-out (3/6/2 6.4.5.3 p.27).
    // The ACK of the first transmission ends the service, the ACK of the repetition finds no waiting frame.
    bool frameCountBit = frameCountBitAfterAck(FirstFrameCountBit, longFrame);
    frameCountBit = frameCountBitAfterAck(frameCountBit, NoFrameWaiting);

    // The next frame is a new service and needs the other FCB, 3/6/2 6.4.4.2 p.25; with the same FCB the other side
    // takes it for a repetition and drops it
    REQUIRE(frameCountBit != FirstFrameCountBit);
    REQUIRE(frameCountBitAfterAck(frameCountBit, shortFrame) == FirstFrameCountBit);
}

TEST_CASE("A service that ends at the repeat limit alternates the frame count bit", "[ft12_protocol]")
{
    // No ACK came for the frame and its FT12_REPEAT_LIMIT repetitions, so the service ends, 3/6/2 6.4.5.2 p.26;
    // sendFt12RepeatedFrame() in app_main.cpp. The next frame is a new service and needs the other FCB, 6.4.4.2 p.25
    bool frameCountBit = frameCountBitAfterRepeatLimit(FirstFrameCountBit);
    REQUIRE(frameCountBit != FirstFrameCountBit);

    // A late ACK of the ended service finds no waiting frame (resetTx() in app_main.cpp) and keeps the FCB
    frameCountBit = frameCountBitAfterAck(frameCountBit, NoFrameWaiting);
    REQUIRE(frameCountBit != FirstFrameCountBit);
}

TEST_CASE("A L_Data.con waits for the ACK of the sent L_Data.ind", "[ft12_protocol]")
{
    const uint8_t conUserData = GENERATE(ReadUserData, LongestUserData);
    constexpr uint8_t indFrame = VARIABLE_FRAME_HEADER_LENGTH + IndUserData;
    const uint8_t conFrame = VARIABLE_FRAME_HEADER_LENGTH + conUserData;

    // The L_Data.req comes while the L_Data.ind waits for its ACK; both directions run at the same time, so its ACK
    // goes at once, KNX Spec. 3.0 3/6/2 6.4.5.1 p.26. Its L_Data.con must wait until the service of the L_Data.ind
    // ends, 6.4.5.2 p.26
    REQUIRE(receivedFrameAccepted(NoFrameHeld, NewFrame));
    REQUIRE(newFrameWaits(indFrame));

    // While the L_Data.con waits, a further frame finds no room for its response and gets no ACK, 6.4.5.2 p.27
    REQUIRE_FALSE(receivedFrameAccepted(conUserData, NewFrame));

    // The ACK of the L_Data.ind ends its service (resetTx() in app_main.cpp), the L_Data.con is a new service with the
    // other FCB, 6.4.5.3 p.27
    bool frameCountBit = frameCountBitAfterAck(FirstFrameCountBit, indFrame);
    REQUIRE_FALSE(newFrameWaits(NoFrameWaiting));
    REQUIRE(frameCountBit != FirstFrameCountBit);

    // After the ACK of the L_Data.con the next new frame has the other FCB again; a late second ACK finds no waiting
    // frame and keeps it
    frameCountBit = frameCountBitAfterAck(frameCountBit, conFrame);
    REQUIRE(frameCountBit == FirstFrameCountBit);
    frameCountBit = frameCountBitAfterAck(frameCountBit, NoFrameWaiting);
    REQUIRE(frameCountBit == FirstFrameCountBit);
}

TEST_CASE("A L_Data.con waits until the L_Data.ind reaches the repeat limit", "[ft12_protocol]")
{
    const uint8_t conUserData = GENERATE(ReadUserData, LongestUserData);
    constexpr uint8_t indFrame = VARIABLE_FRAME_HEADER_LENGTH + IndUserData;
    const uint8_t conFrame = VARIABLE_FRAME_HEADER_LENGTH + conUserData;

    // No ACK comes for the L_Data.ind. Its repetitions keep the waiting frame (sendFt12RepeatedFrame() in
    // app_main.cpp), so the L_Data.con waits until the service ends after FT12_REPEAT_LIMIT repetitions, KNX Spec. 3.0
    // 3/6/2 6.4.5.2 p.27
    REQUIRE(receivedFrameAccepted(NoFrameHeld, NewFrame));
    REQUIRE(newFrameWaits(indFrame));

    // The L_Data.con is a new service with the other FCB, 6.4.4.2 p.25
    bool frameCountBit = frameCountBitAfterRepeatLimit(FirstFrameCountBit);
    REQUIRE_FALSE(newFrameWaits(NoFrameWaiting));
    REQUIRE(frameCountBit != FirstFrameCountBit);

    // After the ACK of the L_Data.con the next new frame has the FCB of the L_Data.ind again; a late ACK keeps it
    frameCountBit = frameCountBitAfterAck(frameCountBit, conFrame);
    REQUIRE(frameCountBit == FirstFrameCountBit);
    frameCountBit = frameCountBitAfterAck(frameCountBit, NoFrameWaiting);
    REQUIRE(frameCountBit == FirstFrameCountBit);
}

TEST_CASE("A repetition of the processed L_Data.req gets its ACK while the L_Data.con is held", "[ft12_protocol]")
{
    constexpr uint8_t heldConUserData = LongestUserData;
    Ft12ReceiveState state;
    state.processed(ReqFrameCountBit, ReqCheckSum);

    // The other side repeats the frame with the same FCB and so the same checksum, KNX Spec. 3.0 3/6/2 6.4.5.3 p.27.
    // It gets its ACK again, although the L_Data.con of the L_Data.req waits; processVariableFrame() drops it
    const bool repetition = state.repeated(ReqFrameCountBit, ReqCheckSum);
    REQUIRE(repetition);
    REQUIRE(receivedFrameAccepted(heldConUserData, repetition));

    // A new frame has the other FCB and the checksum changes with it; it finds no room for its response and gets no
    // ACK, 6.4.5.2 p.27
    constexpr uint8_t newCheckSum = ReqCheckSum + FrameCountBitMask;
    const bool newFrame = state.repeated(!ReqFrameCountBit, newCheckSum);
    REQUIRE_FALSE(newFrame);
    REQUIRE_FALSE(receivedFrameAccepted(heldConUserData, newFrame));
    REQUIRE(receivedFrameAccepted(NoFrameHeld, NewFrame));
    REQUIRE(receivedFrameAccepted(heldConUserData, Repetition));
}

TEST_CASE("A repetition of a processed frame is recognised until the reset of the link", "[ft12_protocol]")
{
    constexpr uint8_t heldConUserData = LongestUserData;
    constexpr uint8_t otherCheckSum = ReqCheckSum + FrameCountBitMask;

    // After a reset no frame was processed (reset() in app_main.cpp)
    Ft12ReceiveState state;
    REQUIRE_FALSE(state.repeated(ReqFrameCountBit, ReqCheckSum));

    // processVariableFrame() processes the frame, resetRx() ends its reception. The repetition (same FCB and checksum,
    // KNX Spec. 3.0 3/6/2 6.4.5.3 p.27) is recognised also after further frames were received, so the L_Data.req does
    // not go to the bus twice
    state.processed(ReqFrameCountBit, ReqCheckSum);
    REQUIRE(state.repeated(ReqFrameCountBit, ReqCheckSum));
    REQUIRE(state.repeated(ReqFrameCountBit, ReqCheckSum));

    // Same FCB with another checksum is a new frame, it is processed; with a held frame it gets no ACK, 6.4.5.2 p.27
    const bool newFrame = state.repeated(ReqFrameCountBit, otherCheckSum);
    REQUIRE_FALSE(newFrame);
    REQUIRE_FALSE(receivedFrameAccepted(heldConUserData, newFrame));

    // The reset of the remote link forgets the processed frame, 6.4.6 p.27 (reset() in app_main.cpp)
    state.reset();
    REQUIRE_FALSE(state.repeated(ReqFrameCountBit, ReqCheckSum));
}

TEST_CASE("The ACK time-out runs from the end of the sent frame", "[ft12_protocol]")
{
    constexpr uint8_t readFrame = VARIABLE_FRAME_HEADER_LENGTH + ReadUserData;
    constexpr uint8_t longFrame = VARIABLE_FRAME_HEADER_LENGTH + LongestUserData;

    // The time-out starts when serial.write() returns (sendFt12withAckWaiting() in app_main.cpp); the whole frame
    // may still wait in the transmit buffer. The exchange time-out runs from the end of the frame, KNX Spec. 3.0
    // 3/6/2 6.4.8 p.29
    REQUIRE(ackTimeoutMs(readFrame, BaudRate, ExchangeTimeoutMs) == ReadAckTimeoutMs);
    REQUIRE(ackTimeoutMs(longFrame, BaudRate, ExchangeTimeoutMs) == LongAckTimeoutMs);
}

TEST_CASE("The status response never sets the data flow control bit", "[ft12_protocol]")
{
    // The BAU answers a REQ_STATUS as secondary station and does not set the DFC bit, KNX Spec. 3.0 3/6/2 6.4.4.3
    // p.26, also while a sent frame waits for its ACK (processFixedFrame() in app_main.cpp)
    const uint8_t controlField = statusResponseControlField();
    REQUIRE((controlField & DataFlowControlMask) == 0);
    REQUIRE(controlField == StatusResponseControlField);
}

TEST_CASE("A REQ_STATUS gets only the status response, a SEND_RESET gets the ACK", "[ft12_protocol]")
{
    // REQUEST/RESPOND: the answer to a REQ_STATUS is the RESPOND frame, KNX Spec. 3.0 3/6/2 6.4.5.4 p.27
    REQUIRE_FALSE(fixedFrameAcknowledged(controlFieldFromByte(ReqStatusControlField)));

    // SEND/CONFIRM: the positive CONFIRM of a SEND_RESET is the single character ACK, 6.4.5.2 p.26
    REQUIRE(fixedFrameAcknowledged(controlFieldFromByte(SendResetControlField)));
}

TEST_CASE("The PEI_Switch.req sequence of knxd switches the transport layer off", "[ft12_protocol]")
{
    uint8_t systemStatus = KnxdSystemStatus;
    REQUIRE(peiSwitchSystemStatus(KnxdNormalMode, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE(systemStatus == KnxdSystemStatus);

    // System status 00h keeps the system status, the Network Layer redirected to the PEI is the Data Link Layer mode.
    // Without the transport layer the bus passes every telegram to the PC.
    REQUIRE(peiSwitchSystemStatus(KnxdLinkLayerMode, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE((systemStatus & BCU_STATUS_TRANSPORT_LAYER) == 0);
    // The link layer stays in the normal mode and acknowledges telegrams to the own address
    REQUIRE((systemStatus & BCU_STATUS_LINK_LAYER) != 0);
    REQUIRE(systemStatus == LinkLayerSystemStatus);
}

TEST_CASE("A PEI_Switch.req to the normal mode switches the transport layer on again", "[ft12_protocol]")
{
    uint8_t systemStatus = KnxdSystemStatus;
    REQUIRE(peiSwitchSystemStatus(KnxdLinkLayerMode, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE((systemStatus & BCU_STATUS_TRANSPORT_LAYER) == 0);

    REQUIRE(peiSwitchSystemStatus(NormalMode, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE(systemStatus == KnxdSystemStatus);
}

TEST_CASE("A PEI_Switch.req to the busmonitor mode switches the transport layer off", "[ft12_protocol]")
{
    // Busmonitor mode is the Data Link Layer mode with system status 90h (3/6/3 3.1.4 p.16). Without the link layer
    // bit the bus sends no acknowledge; the telegrams come as L_Data.ind, not as L_Busmon.ind.
    uint8_t systemStatus = KnxdSystemStatus;
    REQUIRE(peiSwitchSystemStatus(BusmonitorMode, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE(systemStatus == BusmonitorSystemStatus);
    REQUIRE((systemStatus & BCU_STATUS_TRANSPORT_LAYER) == 0);
}

TEST_CASE("A too short PEI_Switch.req does not change the system status", "[ft12_protocol]")
{
    uint8_t systemStatus = KnxdSystemStatus;
    REQUIRE_FALSE(peiSwitchSystemStatus(KnxdLinkLayerMode, PEI_SWITCH_PAYLOAD_LENGTH - 1, systemStatus));
    REQUIRE(systemStatus == KnxdSystemStatus);
}
