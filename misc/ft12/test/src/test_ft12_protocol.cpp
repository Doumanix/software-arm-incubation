/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "ft12_protocol.h"
#include <sblib/eib/bcu_const.h>

#include <algorithm>
#include <iterator>
#include <vector>

#include <catch.hpp>

namespace
{

// Control fields, KNX Spec. 3.0 3/6/2 6.4.4.2 p.25 (primary station) and 6.4.4.3 p.26 (secondary station)
constexpr uint8_t SEND_UDAT_FCB1_CONTROL_FIELD = 0x73; //!< DIR 0, PRM 1, FCB 1, FCV 1, SEND_UDAT 03h
constexpr uint8_t SEND_UDAT_FCB0_CONTROL_FIELD = 0x53; //!< DIR 0, PRM 1, FCB 0, FCV 1, SEND_UDAT 03h
constexpr uint8_t BAU_SEND_UDAT_CONTROL_FIELD = 0xf3;  //!< DIR 1, PRM 1, FCB 1, FCV 1, SEND_UDAT 03h
constexpr uint8_t REQ_STATUS_CONTROL_FIELD = 0x49;     //!< DIR 0, PRM 1, FCB 0, FCV 0, REQ_STATUS 09h

// EMI 2 L_Data.req to the group address 0/0/100, A_GroupValue_Write with the value 1 (KNX Spec. 3.0 3/6/3 3.3.4.2
// p.21) in a FT1.2 variable frame: start, L, L, start, control field, user data, checksum, end
// (3/6/2 6.4.3.3.1 p.23f)
constexpr uint8_t USER_DATA_LENGTH = 10; //!< L: control field and 9 octets of the L_Data.req
// Arithmetic sum modulo 256 of the control field and the user data: 73h + 11h + 0Ch + 64h + E1h + 81h = 256h
constexpr uint8_t CHECK_SUM = 0x56;
constexpr uint8_t VARIABLE_FRAME[VARIABLE_FRAME_HEADER_LENGTH + USER_DATA_LENGTH] = {
    FT_VARIABLE_START, USER_DATA_LENGTH, USER_DATA_LENGTH, FT_VARIABLE_START, SEND_UDAT_FCB1_CONTROL_FIELD,
    0x11, 0x0c, 0x00, 0x00, 0x00, 0x64, 0xe1, 0x00, 0x81, CHECK_SUM, FT_END};
constexpr uint8_t VARIABLE_FRAME_LENGTH = sizeof(VARIABLE_FRAME);
constexpr uint8_t CHECK_SUM_INDEX = VARIABLE_FRAME_LENGTH - 2; //!< The checksum is followed by the end octet
constexpr uint8_t START_INDEX = 0;                             //!< start, L, L, start
constexpr uint8_t FIRST_LENGTH_INDEX = 1;                      //!< start, L, L, start
constexpr uint8_t SECOND_LENGTH_INDEX = 2;                     //!< start, L, L, start
constexpr uint8_t SECOND_START_INDEX = 3;                      //!< start, L, L, start
constexpr uint8_t FIXED_CHECK_SUM_INDEX = 2;                   //!< start, control field, checksum, end

// REQ_STATUS as fixed frame: start, control field, checksum (= control field), end (3/6/2 6.4.3.2 p.23)
constexpr uint8_t REQ_STATUS_FRAME[FIXED_FRAME_LENGTH] = {
    FT_FIXED_START, REQ_STATUS_CONTROL_FIELD, REQ_STATUS_CONTROL_FIELD, FT_END};

// FT1.2 user data lengths L of the frames, KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23f
//! Longest frame: L 24, L 255 with FT12_CEMI
constexpr uint8_t LONGEST_USER_DATA = VARIABLE_FRAME_USER_DATA_LENGTH_MAX;
constexpr uint8_t SHORT_USER_DATA = 15;              //!< A shorter frame that follows it
constexpr uint8_t READ_USER_DATA = 14;               //!< L_Data.req or L_Data.con of an A_Memory_Read
constexpr uint8_t IND_USER_DATA = LONGEST_USER_DATA; //!< A L_Data.ind that waits for its ACK
constexpr uint8_t NO_FRAME_HELD = 0;                 //!< No frame waits for the end of the running service
constexpr bool NEW_FRAME = false;                    //!< The received frame is not a repetition
constexpr bool REPETITION = true;                    //!< The received frame repeats the last processed frame
constexpr uint8_t REQ_CHECK_SUM = 0x3d;              //!< Any checksum of a L_Data.req, its repetition repeats it
constexpr uint8_t FRAME_COUNT_BIT_Msk = 1 << 5;      //!< FCB in the control field, 3/6/2 6.4.4.2 p.25
// FCB of a L_Data.req with the control field 53h, 3/6/2 6.4.4.2 p.25
constexpr bool REQ_FRAME_COUNT_BIT = false;

constexpr uint32_t BAUD_RATE = 19200;        //!< FT12_BAUD_RATE in config.h
constexpr uint32_t EXCHANGE_TIMEOUT_MS = 54; //!< ft12ExchangeTimeoutMs in app_main.cpp: 510 bits = 27 ms, twice
// ACK time-outs: frame of L + 6 octets with 11 bits each (start, 8 data, even parity, stop, 3/6/2 6.4.2 p.22) at
// 19200 baud, rounded up to full milliseconds, plus EXCHANGE_TIMEOUT_MS
constexpr uint32_t READ_ACK_TIMEOUT_MS = 66; //!< L 14: 20 x 11 bits = 220 bits = 11.5 ms -> 12 ms + 54 ms
#if defined(FT12_CEMI)
constexpr uint32_t LONG_ACK_TIMEOUT_MS = 204; //!< L 255: 261 x 11 bits = 2871 bits = 149.5 ms -> 150 ms + 54 ms
#else
constexpr uint32_t LONG_ACK_TIMEOUT_MS = 72; //!< L 24: 30 x 11 bits = 330 bits = 17.2 ms -> 18 ms + 54 ms
#endif

constexpr uint8_t DATA_FLOW_CONTROL_Msk = 1 << 4;  //!< DFC in the control field of the secondary station
//! DIR 1, PRM 0, RES 0, DFC 0, RESPOND_STATUS 0Bh, 6.4.4.3 p.26
constexpr uint8_t STATUS_RESPONSE_CONTROL_FIELD = 0x8b;
constexpr uint8_t SEND_RESET_CONTROL_FIELD = 0x40; //!< DIR 0, PRM 1, FCB 0, FCV 0, SEND_RESET 00h, 6.4.4.2 p.25

#if defined(FT12_CEMI)
// The length octet of a variable frame allows L 255; the cEMI mode uses that on purpose, deviating from the range
// 2..24 of KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23f, so that L_Data_Extended frames fit
constexpr uint8_t CEMI_LONGEST_USER_DATA = 255;
constexpr uint16_t CEMI_FRAME_SIZE = 261; //!< start, L, L, start, 255 octets of user data, checksum, end
// A RingBuffer of 128 octets, the transmit buffer of the serial port, holds 127 (sblib RingBuffer::full())
constexpr FtFrameLength TRANSMIT_BUFFER_CAPACITY = 127;
// A RingBuffer of 256 octets, the receive buffer of the serial port in the cEMI mode, holds 255
constexpr uint16_t RECEIVE_BUFFER_CAPACITY = 255;
#else
constexpr uint8_t EMI_LONGEST_USER_DATA = 24; //!< L 2..24, KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23f
#endif

// PEI_Switch.req payloads: system status, redirections LL NL TLG TLC TLL AL MAN PEI USR res (3/6/3 3.1.4 p.15f,
// Figure 2). knxd (driver ft12) sends KNXD_NORMAL_MODE and then KNXD_LINK_LAYER_MODE ("Data Link Layer") when it
// opens the interface. NORMAL_MODE is "Normal Mode", BUSMONITOR_MODE is "Data Link Layer (Busmonitor mode)".
constexpr uint8_t KNXD_NORMAL_MODE[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x1e, 0x12, 0x34, 0x56, 0x78, 0x9a };
constexpr uint8_t KNXD_LINK_LAYER_MODE[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x00, 0x18, 0x34, 0x56, 0x78, 0x0a };
constexpr uint8_t NORMAL_MODE[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x00, 0x12, 0x34, 0x56, 0x78, 0x9a };
constexpr uint8_t BUSMONITOR_MODE[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x90, 0x18, 0x34, 0x56, 0x78, 0x0a };
// System status of KNXD_NORMAL_MODE, also of BcuFt12::begin()
constexpr uint8_t KNXD_SYSTEM_STATUS = 0x1e;
// KNXD_SYSTEM_STATUS without the transport layer (04h), with the parity bit 80h (sblib bcu_const.h)
constexpr uint8_t LINK_LAYER_SYSTEM_STATUS = 0x9a;
constexpr uint8_t BUSMONITOR_SYSTEM_STATUS = 0x90; //!< 3/6/3 3.1.4 p.15f
constexpr uint8_t NO_FRAME_WAITING = 0; //!< ftFrameOutBufferLength after resetTx() in app_main.cpp
// FCB of the first frame after a reset, KNX Spec. 3.0 3/6/2 6.4.6 p.27; sendFrameCountBit in app_main.cpp
constexpr bool FIRST_FRAME_COUNT_BIT = true;

} // namespace

TEST_CASE("The control field is converted in both directions", "[ft12_protocol]")
{
    const uint8_t controlField = GENERATE(SEND_UDAT_FCB1_CONTROL_FIELD, SEND_UDAT_FCB0_CONTROL_FIELD,
                                          BAU_SEND_UDAT_CONTROL_FIELD, REQ_STATUS_CONTROL_FIELD);
    REQUIRE(controlFieldToByte(controlFieldFromByte(controlField)) == controlField);

    const FtControlField bauSendUdat = controlFieldFromByte(BAU_SEND_UDAT_CONTROL_FIELD);
    REQUIRE(bauSendUdat.fromBCUtoDevice);
    REQUIRE(bauSendUdat.isRequest);
    REQUIRE(bauSendUdat.frameCountBit);
    REQUIRE(bauSendUdat.frameCountBitValid);
    REQUIRE(bauSendUdat.functionCode == FC_SEND_UDAT);
}

TEST_CASE("A variable frame is checked by start, length, end and checksum", "[ft12_protocol]")
{
    REQUIRE(calcCheckSum(VARIABLE_FRAME, USER_DATA_LENGTH) == CHECK_SUM);
    REQUIRE(isValidVariableFrameHeader(VARIABLE_FRAME, VARIABLE_FRAME_LENGTH) == FtError::FT_NO_ERROR);

    uint8_t frame[VARIABLE_FRAME_LENGTH];
    std::copy(std::begin(VARIABLE_FRAME), std::end(VARIABLE_FRAME), frame);
    frame[CHECK_SUM_INDEX]++;
    REQUIRE(isValidVariableFrameHeader(frame, VARIABLE_FRAME_LENGTH) == FtError::FT_INVALID_CHECKSUM);

    std::copy(std::begin(VARIABLE_FRAME), std::end(VARIABLE_FRAME), frame);
    frame[SECOND_LENGTH_INDEX]++;
    REQUIRE(isValidVariableFrameHeader(frame, VARIABLE_FRAME_LENGTH) == FtError::FT_INVALID_LENGTH);

    REQUIRE(isValidVariableFrameHeader(VARIABLE_FRAME, VARIABLE_FRAME_LENGTH - 1) == FtError::FT_INVALID_END);
}

TEST_CASE("A fixed frame is checked by start, end and checksum", "[ft12_protocol]")
{
    REQUIRE(isValidFixedFrameHeader(REQ_STATUS_FRAME, FIXED_FRAME_LENGTH) == FtError::FT_NO_ERROR);
    REQUIRE(isValidFixedFrameHeader(REQ_STATUS_FRAME, FIXED_FRAME_LENGTH - 1) == FtError::FT_TOO_SHORT);

    uint8_t frame[FIXED_FRAME_LENGTH];
    std::copy(std::begin(REQ_STATUS_FRAME), std::end(REQ_STATUS_FRAME), frame);
    frame[FIXED_CHECK_SUM_INDEX]++;
    REQUIRE(isValidFixedFrameHeader(frame, FIXED_FRAME_LENGTH) == FtError::FT_INVALID_CHECKSUM);
}

TEST_CASE("The ACK of a repeated frame does not alternate the frame count bit again", "[ft12_protocol]")
{
    constexpr FtFrameLength LONG_FRAME = VARIABLE_FRAME_HEADER_LENGTH + LONGEST_USER_DATA;
    constexpr FtFrameLength SHORT_FRAME = VARIABLE_FRAME_HEADER_LENGTH + SHORT_USER_DATA;

    // The long frame was repeated with the same FCB, because its ACK came after the time-out (3/6/2 6.4.5.3 p.27).
    // The ACK of the first transmission ends the service, the ACK of the repetition finds no waiting frame.
    bool frameCountBit = frameCountBitAfterAck(FIRST_FRAME_COUNT_BIT, LONG_FRAME);
    frameCountBit = frameCountBitAfterAck(frameCountBit, NO_FRAME_WAITING);

    // The next frame is a new service and needs the other FCB, 3/6/2 6.4.4.2 p.25; with the same FCB the other side
    // takes it for a repetition and drops it
    REQUIRE(frameCountBit != FIRST_FRAME_COUNT_BIT);
    REQUIRE(frameCountBitAfterAck(frameCountBit, SHORT_FRAME) == FIRST_FRAME_COUNT_BIT);
}

TEST_CASE("A service that ends at the repeat limit alternates the frame count bit", "[ft12_protocol]")
{
    // No ACK came for the frame and its FT12_REPEAT_LIMIT repetitions, so the service ends, 3/6/2 6.4.5.2 p.26;
    // sendFt12RepeatedFrame() in app_main.cpp. The next frame is a new service and needs the other FCB, 6.4.4.2 p.25
    bool frameCountBit = frameCountBitAfterRepeatLimit(FIRST_FRAME_COUNT_BIT);
    REQUIRE(frameCountBit != FIRST_FRAME_COUNT_BIT);

    // A late ACK of the ended service finds no waiting frame (resetTx() in app_main.cpp) and keeps the FCB
    frameCountBit = frameCountBitAfterAck(frameCountBit, NO_FRAME_WAITING);
    REQUIRE(frameCountBit != FIRST_FRAME_COUNT_BIT);
}

TEST_CASE("A L_Data.con waits for the ACK of the sent L_Data.ind", "[ft12_protocol]")
{
    const uint8_t conUserData = GENERATE(READ_USER_DATA, LONGEST_USER_DATA);
    constexpr FtFrameLength IND_FRAME = VARIABLE_FRAME_HEADER_LENGTH + IND_USER_DATA;
    const FtFrameLength conFrame = VARIABLE_FRAME_HEADER_LENGTH + conUserData;

    // The L_Data.req comes while the L_Data.ind waits for its ACK; both directions run at the same time, so its ACK
    // goes at once, KNX Spec. 3.0 3/6/2 6.4.5.1 p.26. Its L_Data.con must wait until the service of the L_Data.ind
    // ends, 6.4.5.2 p.26
    REQUIRE(receivedFrameAccepted(NO_FRAME_HELD, NEW_FRAME));
    REQUIRE(newFrameWaits(IND_FRAME));

    // While the L_Data.con waits, a further frame finds no room for its response and gets no ACK, 6.4.5.2 p.27
    REQUIRE_FALSE(receivedFrameAccepted(conUserData, NEW_FRAME));

    // The ACK of the L_Data.ind ends its service (resetTx() in app_main.cpp), the L_Data.con is a new service with the
    // other FCB, 6.4.5.3 p.27
    bool frameCountBit = frameCountBitAfterAck(FIRST_FRAME_COUNT_BIT, IND_FRAME);
    REQUIRE_FALSE(newFrameWaits(NO_FRAME_WAITING));
    REQUIRE(frameCountBit != FIRST_FRAME_COUNT_BIT);

    // After the ACK of the L_Data.con the next new frame has the other FCB again; a late second ACK finds no waiting
    // frame and keeps it
    frameCountBit = frameCountBitAfterAck(frameCountBit, conFrame);
    REQUIRE(frameCountBit == FIRST_FRAME_COUNT_BIT);
    frameCountBit = frameCountBitAfterAck(frameCountBit, NO_FRAME_WAITING);
    REQUIRE(frameCountBit == FIRST_FRAME_COUNT_BIT);
}

TEST_CASE("A L_Data.con waits until the L_Data.ind reaches the repeat limit", "[ft12_protocol]")
{
    const uint8_t conUserData = GENERATE(READ_USER_DATA, LONGEST_USER_DATA);
    constexpr FtFrameLength IND_FRAME = VARIABLE_FRAME_HEADER_LENGTH + IND_USER_DATA;
    const FtFrameLength conFrame = VARIABLE_FRAME_HEADER_LENGTH + conUserData;

    // No ACK comes for the L_Data.ind. Its repetitions keep the waiting frame (sendFt12RepeatedFrame() in
    // app_main.cpp), so the L_Data.con waits until the service ends after FT12_REPEAT_LIMIT repetitions, KNX Spec. 3.0
    // 3/6/2 6.4.5.2 p.27
    REQUIRE(receivedFrameAccepted(NO_FRAME_HELD, NEW_FRAME));
    REQUIRE(newFrameWaits(IND_FRAME));

    // The L_Data.con is a new service with the other FCB, 6.4.4.2 p.25
    bool frameCountBit = frameCountBitAfterRepeatLimit(FIRST_FRAME_COUNT_BIT);
    REQUIRE_FALSE(newFrameWaits(NO_FRAME_WAITING));
    REQUIRE(frameCountBit != FIRST_FRAME_COUNT_BIT);

    // After the ACK of the L_Data.con the next new frame has the FCB of the L_Data.ind again; a late ACK keeps it
    frameCountBit = frameCountBitAfterAck(frameCountBit, conFrame);
    REQUIRE(frameCountBit == FIRST_FRAME_COUNT_BIT);
    frameCountBit = frameCountBitAfterAck(frameCountBit, NO_FRAME_WAITING);
    REQUIRE(frameCountBit == FIRST_FRAME_COUNT_BIT);
}

TEST_CASE("A repetition of the processed L_Data.req gets its ACK while the L_Data.con is held", "[ft12_protocol]")
{
    constexpr uint8_t HELD_CON_USER_DATA = LONGEST_USER_DATA;
    Ft12ReceiveState state;
    state.processed(REQ_FRAME_COUNT_BIT, REQ_CHECK_SUM);

    // The other side repeats the frame with the same FCB and so the same checksum, KNX Spec. 3.0 3/6/2 6.4.5.3 p.27.
    // It gets its ACK again, although the L_Data.con of the L_Data.req waits; processVariableFrame() drops it
    const bool repetition = state.repeated(REQ_FRAME_COUNT_BIT, REQ_CHECK_SUM);
    REQUIRE(repetition);
    REQUIRE(receivedFrameAccepted(HELD_CON_USER_DATA, repetition));

    // A new frame has the other FCB and the checksum changes with it; it finds no room for its response and gets no
    // ACK, 6.4.5.2 p.27
    constexpr uint8_t NEW_CHECK_SUM = REQ_CHECK_SUM + FRAME_COUNT_BIT_Msk;
    const bool newFrame = state.repeated(!REQ_FRAME_COUNT_BIT, NEW_CHECK_SUM);
    REQUIRE_FALSE(newFrame);
    REQUIRE_FALSE(receivedFrameAccepted(HELD_CON_USER_DATA, newFrame));
    REQUIRE(receivedFrameAccepted(NO_FRAME_HELD, NEW_FRAME));
    REQUIRE(receivedFrameAccepted(HELD_CON_USER_DATA, REPETITION));
}

TEST_CASE("A repetition of a processed frame is recognised until the reset of the link", "[ft12_protocol]")
{
    constexpr uint8_t HELD_CON_USER_DATA = LONGEST_USER_DATA;
    constexpr uint8_t OTHER_CHECK_SUM = REQ_CHECK_SUM + FRAME_COUNT_BIT_Msk;

    // After a reset no frame was processed (reset() in app_main.cpp)
    Ft12ReceiveState state;
    REQUIRE_FALSE(state.repeated(REQ_FRAME_COUNT_BIT, REQ_CHECK_SUM));

    // processVariableFrame() processes the frame, resetRx() ends its reception. The repetition (same FCB and checksum,
    // KNX Spec. 3.0 3/6/2 6.4.5.3 p.27) is recognised also after further frames were received, so the L_Data.req does
    // not go to the bus twice
    state.processed(REQ_FRAME_COUNT_BIT, REQ_CHECK_SUM);
    REQUIRE(state.repeated(REQ_FRAME_COUNT_BIT, REQ_CHECK_SUM));
    REQUIRE(state.repeated(REQ_FRAME_COUNT_BIT, REQ_CHECK_SUM));

    // Same FCB with another checksum is a new frame, it is processed; with a held frame it gets no ACK, 6.4.5.2 p.27
    const bool newFrame = state.repeated(REQ_FRAME_COUNT_BIT, OTHER_CHECK_SUM);
    REQUIRE_FALSE(newFrame);
    REQUIRE_FALSE(receivedFrameAccepted(HELD_CON_USER_DATA, newFrame));

    // The reset of the remote link forgets the processed frame, 6.4.6 p.27 (reset() in app_main.cpp)
    state.reset();
    REQUIRE_FALSE(state.repeated(REQ_FRAME_COUNT_BIT, REQ_CHECK_SUM));
}

TEST_CASE("The ACK time-out runs from the end of the sent frame", "[ft12_protocol]")
{
    constexpr FtFrameLength READ_FRAME = VARIABLE_FRAME_HEADER_LENGTH + READ_USER_DATA;
    constexpr FtFrameLength LONG_FRAME = VARIABLE_FRAME_HEADER_LENGTH + LONGEST_USER_DATA;

    // The time-out starts when serial.write() returns (sendFt12withAckWaiting() in app_main.cpp); the whole frame
    // may still wait in the transmit buffer. The exchange time-out runs from the end of the frame, KNX Spec. 3.0
    // 3/6/2 6.4.8 p.29
    REQUIRE(ackTimeoutMs(READ_FRAME, BAUD_RATE, EXCHANGE_TIMEOUT_MS) == READ_ACK_TIMEOUT_MS);
    REQUIRE(ackTimeoutMs(LONG_FRAME, BAUD_RATE, EXCHANGE_TIMEOUT_MS) == LONG_ACK_TIMEOUT_MS);
}

TEST_CASE("The status response never sets the data flow control bit", "[ft12_protocol]")
{
    // The BAU answers a REQ_STATUS as secondary station and does not set the DFC bit, KNX Spec. 3.0 3/6/2 6.4.4.3
    // p.26, also while a sent frame waits for its ACK (processFixedFrame() in app_main.cpp)
    const uint8_t controlField = statusResponseControlField();
    REQUIRE((controlField & DATA_FLOW_CONTROL_Msk) == 0);
    REQUIRE(controlField == STATUS_RESPONSE_CONTROL_FIELD);
}

TEST_CASE("A REQ_STATUS gets only the status response, a SEND_RESET gets the ACK", "[ft12_protocol]")
{
    // REQUEST/RESPOND: the answer to a REQ_STATUS is the RESPOND frame, KNX Spec. 3.0 3/6/2 6.4.5.4 p.27
    REQUIRE_FALSE(fixedFrameAcknowledged(controlFieldFromByte(REQ_STATUS_CONTROL_FIELD)));

    // SEND/CONFIRM: the positive CONFIRM of a SEND_RESET is the single character ACK, 6.4.5.2 p.26
    REQUIRE(fixedFrameAcknowledged(controlFieldFromByte(SEND_RESET_CONTROL_FIELD)));
}

TEST_CASE("The PEI_Switch.req sequence of knxd switches the transport layer off", "[ft12_protocol]")
{
    uint8_t systemStatus = KNXD_SYSTEM_STATUS;
    REQUIRE(peiSwitchSystemStatus(KNXD_NORMAL_MODE, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE(systemStatus == KNXD_SYSTEM_STATUS);

    // System status 00h keeps the system status, the Network Layer redirected to the PEI is the Data Link Layer mode.
    // Without the transport layer the bus passes every telegram to the PC.
    REQUIRE(peiSwitchSystemStatus(KNXD_LINK_LAYER_MODE, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE((systemStatus & BCU_STATUS_TRANSPORT_LAYER) == 0);
    // The link layer stays in the normal mode and acknowledges telegrams to the own address
    REQUIRE((systemStatus & BCU_STATUS_LINK_LAYER) != 0);
    REQUIRE(systemStatus == LINK_LAYER_SYSTEM_STATUS);
}

TEST_CASE("A PEI_Switch.req to the normal mode switches the transport layer on again", "[ft12_protocol]")
{
    uint8_t systemStatus = KNXD_SYSTEM_STATUS;
    REQUIRE(peiSwitchSystemStatus(KNXD_LINK_LAYER_MODE, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE((systemStatus & BCU_STATUS_TRANSPORT_LAYER) == 0);

    REQUIRE(peiSwitchSystemStatus(NORMAL_MODE, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE(systemStatus == KNXD_SYSTEM_STATUS);
}

TEST_CASE("A PEI_Switch.req to the busmonitor mode switches the transport layer off", "[ft12_protocol]")
{
    // Busmonitor mode is the Data Link Layer mode with system status 90h (3/6/3 3.1.4 p.16). Without the link layer
    // bit the bus sends no acknowledge; the telegrams come as L_Data.ind, not as L_Busmon.ind.
    uint8_t systemStatus = KNXD_SYSTEM_STATUS;
    REQUIRE(peiSwitchSystemStatus(BUSMONITOR_MODE, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE(systemStatus == BUSMONITOR_SYSTEM_STATUS);
    REQUIRE((systemStatus & BCU_STATUS_TRANSPORT_LAYER) == 0);
}

TEST_CASE("A too short PEI_Switch.req does not change the system status", "[ft12_protocol]")
{
    uint8_t systemStatus = KNXD_SYSTEM_STATUS;
    REQUIRE_FALSE(peiSwitchSystemStatus(KNXD_LINK_LAYER_MODE, PEI_SWITCH_PAYLOAD_LENGTH - 1, systemStatus));
    REQUIRE(systemStatus == KNXD_SYSTEM_STATUS);
}

TEST_CASE("The longest variable frame is accepted", "[ft12_protocol]")
{
#if defined(FT12_CEMI)
    REQUIRE(VARIABLE_FRAME_USER_DATA_LENGTH_MAX == CEMI_LONGEST_USER_DATA);
    REQUIRE(FT_FRAME_SIZE == CEMI_FRAME_SIZE);
#else
    REQUIRE(VARIABLE_FRAME_USER_DATA_LENGTH_MAX == EMI_LONGEST_USER_DATA);
#endif
    // start, L, L, start, control field and user data, checksum, end (3/6/2 6.4.3.3.1 p.23f);
    // the user data are all zero
    std::vector<uint8_t> frame(VARIABLE_FRAME_HEADER_LENGTH + LONGEST_USER_DATA, 0);
    frame[START_INDEX] = FT_VARIABLE_START;
    frame[FIRST_LENGTH_INDEX] = LONGEST_USER_DATA;
    frame[SECOND_LENGTH_INDEX] = LONGEST_USER_DATA;
    frame[SECOND_START_INDEX] = FT_VARIABLE_START;
    frame[CONTROL_FIELD_INDEX] = SEND_UDAT_FCB1_CONTROL_FIELD;
    frame[frame.size() - 2] = calcCheckSum(frame.data(), LONGEST_USER_DATA);
    frame[frame.size() - 1] = FT_END;
    REQUIRE(isValidVariableFrameHeader(frame.data(), static_cast<FtFrameLength>(frame.size())) == FtError::FT_NO_ERROR);
}

#if defined(FT12_CEMI)
TEST_CASE("A long frame is written to the serial port in parts that fit into the transmit buffer",
          "[ft12_protocol]")
{
    // L_Data.con L 14 and L 255; 127 and 128 octets are the limits of the transmit buffer
    const FtFrameLength frameLength = GENERATE(FtFrameLength(VARIABLE_FRAME_HEADER_LENGTH + READ_USER_DATA),
                                               TRANSMIT_BUFFER_CAPACITY, FtFrameLength(TRANSMIT_BUFFER_CAPACITY + 1),
                                               FtFrameLength(VARIABLE_FRAME_HEADER_LENGTH + LONGEST_USER_DATA));

    // A part that does not fit into the empty transmit buffer never starts the idle transmitter (sblib
    // Serial::write())
    FtFrameLength writtenLength = 0;
    while (writtenLength < frameLength)
    {
        const FtFrameLength chunkLength = transmitChunkLength(frameLength - writtenLength);
        REQUIRE(chunkLength > 0);
        REQUIRE(chunkLength <= TRANSMIT_BUFFER_CAPACITY);
        writtenLength += chunkLength;
    }
    REQUIRE(writtenLength == frameLength);
}
#endif

#if defined(FT12_CEMI)
TEST_CASE("The octets received while the transmit buffer waits count the part of the frame that does not fit",
          "[ft12_protocol]")
{
    // writeFrame() waits for the part beyond the transmit buffer (sblib Serial::write(data, count)), serial.flush()
    // for the frame and the ACK in the transmit buffer (sblib Serial::flush()); plus 2 octets before the wait.
    // Frame of 20 octets: 20 + ACK = 21 -> 23. 127 octets: 127 + ACK = 128 -> 130. 128 octets: the flush wait is
    // limited to the full buffer and the ACK, 128 -> 130. 261 octets: 261 - 127 = 134 -> 136.
    const auto [frameLength, octets] = GENERATE(table<uint16_t, uint16_t>({{20, 23}, {127, 130}, {128, 130},
                                                                            {261, 136}}));
    REQUIRE(octetsReceivedWhileTransmitWaits(frameLength) == octets);
}

TEST_CASE("The receive buffer takes the octets up to its capacity", "[ft12_protocol]")
{
    REQUIRE(receiveBufferTakes(RECEIVE_BUFFER_CAPACITY));
    REQUIRE_FALSE(receiveBufferTakes(RECEIVE_BUFFER_CAPACITY + 1));
}

TEST_CASE("The receive buffer takes all octets that arrive while the longest frame is written", "[ft12_protocol]")
{
    // A L_Data.con L 255 waits 134 octet times in writeFrame(), while the other side may send a frame of the same
    // length (KNX Spec. 3.0 3/6/2 6.4.5.1 p.26, both directions run at the same time); 128 octets were too few
    REQUIRE(receiveBufferTakes(octetsReceivedWhileTransmitWaits(VARIABLE_FRAME_HEADER_LENGTH + LONGEST_USER_DATA)));
}
#endif

#if defined(FT12_CEMI)
TEST_CASE("The cEMI module starts without transport layer", "[ft12_protocol]")
{
    // Without the transport layer the bus passes every correct telegram to the PC. The link layer stays in the normal
    // mode and acknowledges telegrams to the own address. 1Eh without the transport layer (04h), with the parity bit
    // (80h) is 9Ah (sblib bcu_const.h)
    REQUIRE((INITIAL_SYSTEM_STATUS & BCU_STATUS_TRANSPORT_LAYER) == 0);
    REQUIRE((INITIAL_SYSTEM_STATUS & BCU_STATUS_LINK_LAYER) != 0);
    REQUIRE(INITIAL_SYSTEM_STATUS == LINK_LAYER_SYSTEM_STATUS);
}
#else
TEST_CASE("The EMI module starts with transport layer", "[ft12_protocol]")
{
    // knxd switches it off with its PEI_Switch.req, see above
    REQUIRE(INITIAL_SYSTEM_STATUS == KNXD_SYSTEM_STATUS);
}
#endif
