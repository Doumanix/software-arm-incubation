/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <ft12_protocol.h>
#include <sblib/eib/bcu_const.h>

#include <catch.hpp>

namespace
{

#if defined(FT12_CEMI)
// FT1.2 user data lengths L of the frames, KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23; L 253 and 254 were followed by a lost
// L_Data.con in the HIL 676, L 248 was not, because its following frame was repeated as well
constexpr uint8_t LongUserData248 = 248;
constexpr uint8_t LongUserData252 = 252;
constexpr uint8_t LongUserData253 = 253;
// System status 1Eh of the EMI module without the transport layer (04h), with the parity bit 80h (sblib
// BCU_STATUS_TRANSPORT_LAYER, BCU_STATUS_PARITY)
constexpr uint8_t CemiInitialSystemStatus = 0x9a;
#endif
// Longest FT1.2 user data length L: 255 in the cEMI mode, 24 in the EMI mode (ft12_protocol.h, 3/6/2 6.4.3.3.1 p.23)
constexpr uint8_t LongestUserData = VARIABLE_FRAME_USER_DATA_LENGTH_MAX;
constexpr uint8_t ShortUserData = 15;                //!< The following frame gw14 in the HIL 676
constexpr uint8_t ReadUserData = 14;                 //!< L_Data.req/con of the Memory_Read read63 in the HIL 676
// Longest frame in octets: 261 in the cEMI mode, 30 in the EMI mode
constexpr uint16_t LongestFrameLength = VARIABLE_FRAME_HEADER_LENGTH + LongestUserData;
#if defined(FT12_CEMI)
// Octet times loop() waits for the longest frame, FT1.2 L 255: 261 - 127 = 134 octets do not fit into the transmit
// buffer (sblib Serial::write(const uint8_t*, uint32_t))
constexpr uint16_t LongestFrameWaitOctets = LongestFrameLength - FT12_TRANSMIT_BUFFER_CAPACITY;
#else
// Octet times loop() waits for the longest frame, EMI L 24: the frame and the ACK fit into the transmit buffer,
// serial.flush() waits for both (sblib Serial::flush())
constexpr uint16_t LongestFrameWaitOctets = LongestFrameLength + 1;
#endif
#if defined(FT12_CEMI)
constexpr uint8_t IndUserData = 77;                  //!< L_Data.ind sent before the L_Data.con in the HIL 708, 13.078 s
#else
constexpr uint8_t IndUserData = LongestUserData;     //!< Longest L_Data.ind in the EMI mode
#endif
constexpr FtFrameLength NoFrameWaiting = 0;          //!< ftFrameOutBufferLength after resetTx(), app_main.cpp:77
constexpr uint8_t NoFrameHeld = 0;                   //!< No frame waits for the end of the running service
constexpr bool NewFrame = false;                     //!< The received frame is not a repetition
constexpr bool Repetition = true;                    //!< The received frame repeats the last processed frame
constexpr uint8_t ReqCheckSum = 0x3d;                //!< Any checksum of a L_Data.req, its repetition repeats it
constexpr uint8_t FrameCountBitMask = 1 << 5;        //!< FCB in the control field, 3/6/2 6.4.4.2 p.25

constexpr uint32_t BaudRate = 19200;                 //!< FT12_BAUD_RATE in config.h:23
constexpr uint32_t ExchangeTimeoutMs = 54;           //!< ft12ExchangeTimeoutMs in app_main.cpp:34, 2 x 27 ms

// ACK time-outs: frame of L + 6 octets with 11 bits each (start, 8 data, even parity, stop, 3/6/2 6.4.2 p.22) at
// 19200 baud, rounded up to full milliseconds, plus ExchangeTimeoutMs
constexpr uint32_t ReadAckTimeoutMs = 66;            //!< L 14: 20 x 11 bits = 220 bits = 11.5 ms -> 12 ms + 54 ms
#if defined(FT12_CEMI)
constexpr uint8_t LongAckTimeoutUserData = LongUserData253;
constexpr uint32_t LongAckTimeoutMs = 203;           //!< L 253: 259 x 11 bits = 2849 bits = 148.4 ms -> 149 ms + 54 ms
#else
constexpr uint8_t LongAckTimeoutUserData = LongestUserData;
constexpr uint32_t LongAckTimeoutMs = 72;            //!< L 24: 30 x 11 bits = 330 bits = 17.2 ms -> 18 ms + 54 ms
#endif

constexpr uint8_t DataFlowControlMask = 1 << 4;      //!< DFC in the control field of the secondary station, 6.4.4.3 p.26
constexpr uint8_t StatusResponseControlField = 0x8b; //!< DIR 1, PRM 0, RES 0, DFC 0, RESPOND_STATUS 0Bh, 6.4.4.3 p.26
constexpr uint8_t SendResetControlField = 0x40;      //!< DIR 0, PRM 1, FCB 0, FCV 0, SEND_RESET 00h, 6.4.4.2 p.25
constexpr uint8_t ReqStatusControlField = 0x49;      //!< DIR 0, PRM 1, FCB 0, FCV 0, REQ_STATUS 09h, 6.4.4.2 p.25

#if !defined(FT12_CEMI)
// PEI_Switch.req payloads: system status, redirections LL NL TLG TLC TLL AL MAN PEI USR res (3/6/3 3.1.4 p.15f,
// Figure 2). knxd 0.14.73 (driver ft12) sends KnxdNormalMode and then KnxdLinkLayerMode ("Data Link Layer") when it
// opens the interface. NormalMode is "Normal Mode", BusmonitorMode is "Data Link Layer (Busmonitor mode)".
constexpr uint8_t KnxdNormalMode[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x1e, 0x12, 0x34, 0x56, 0x78, 0x9a };
constexpr uint8_t KnxdLinkLayerMode[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x00, 0x18, 0x34, 0x56, 0x78, 0x0a };
constexpr uint8_t NormalMode[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x00, 0x12, 0x34, 0x56, 0x78, 0x9a };
constexpr uint8_t BusmonitorMode[PEI_SWITCH_PAYLOAD_LENGTH] = { 0x90, 0x18, 0x34, 0x56, 0x78, 0x0a };
// System status of KnxdNormalMode, also of BcuFt12::begin() (bcu_ft12.cpp:45)
constexpr uint8_t KnxdSystemStatus = 0x1e;
// KnxdSystemStatus without the transport layer (04h), with the parity bit 80h (sblib
// BCU_STATUS_TRANSPORT_LAYER, BCU_STATUS_PARITY)
constexpr uint8_t LinkLayerSystemStatus = 0x9a;
constexpr uint8_t BusmonitorSystemStatus = 0x90;     //!< 3/6/3 3.1.4 p.15f
#endif

} // namespace

TEST_CASE("The status response never sets the data flow control bit", "[ft12_protocol]")
{
    // The BAU answers a REQ_STATUS as secondary station and does not set the DFC bit, KNX Spec. 3.0 3/6/2 6.4.4.3
    // p.26, also while a sent frame waits for its ACK (app_main.cpp processFixedFrame())
    const uint8_t controlField = statusResponseControlField();
    REQUIRE((controlField & DataFlowControlMask) == 0);
    REQUIRE(controlField == StatusResponseControlField);
}

TEST_CASE("A REQ_STATUS gets only the status response, a SEND_RESET gets the ACK", "[ft12_protocol]")
{
    // REQUEST/RESPOND: the answer to a REQ_STATUS is the RESPOND frame, KNX Spec. 3.0 3/6/2 6.4.5.4 p.27; the ACK
    // before it was seen in the HIL 748 (E7)
    REQUIRE_FALSE(fixedFrameAcknowledged(controlFieldFromByte(ReqStatusControlField)));

    // SEND/CONFIRM: the positive CONFIRM of a SEND_RESET is the single character ACK, 6.4.5.2 p.26
    REQUIRE(fixedFrameAcknowledged(controlFieldFromByte(SendResetControlField)));
}

TEST_CASE("The ACK of a repeated frame does not alternate the frame count bit again", "[ft12_protocol]")
{
#if defined(FT12_CEMI)
    const uint8_t longUserData = GENERATE(LongUserData248, LongUserData252, LongUserData253, LongestUserData);
#else
    const uint8_t longUserData = LongestUserData;
#endif
    const FtFrameLength longFrame = VARIABLE_FRAME_HEADER_LENGTH + longUserData;
    const FtFrameLength shortFrame = VARIABLE_FRAME_HEADER_LENGTH + ShortUserData;
    // FCB of the first frame after a reset, KNX Spec. 3.0 3/6/2 6.4.6 p.27; sendFrameCountBit in app_main.cpp:51
    const bool longFrameCountBit = true;

    // The long frame was repeated with the same FCB, because its ACK came after the time-out (3/6/2 6.4.5.3 p.27).
    // The ACK of the first transmission ends the service, the ACK of the repetition finds no waiting frame.
    bool frameCountBit = frameCountBitAfterAck(longFrameCountBit, longFrame);
    frameCountBit = frameCountBitAfterAck(frameCountBit, NoFrameWaiting);

    // The next frame is a new service and needs the other FCB, 3/6/2 6.4.4.2 p.25; with the same FCB knxd takes it
    // for a repetition and drops it, so its L_Data.con is lost
    REQUIRE(frameCountBit != longFrameCountBit);
    REQUIRE(frameCountBitAfterAck(frameCountBit, shortFrame) == longFrameCountBit);
}

TEST_CASE("A service that ends at the repeat limit alternates the frame count bit", "[ft12_protocol]")
{
    // FCB of the first frame after a reset, KNX Spec. 3.0 3/6/2 6.4.6 p.27; sendFrameCountBit in app_main.cpp:51
    const bool endedFrameCountBit = true;

    // No ACK came for the frame and its FT12_REPEAT_LIMIT repetitions, so the service ends, 3/6/2 6.4.5.2 p.26;
    // sendFt12RepeatedFrame() in app_main.cpp. The next frame is a new service and needs the other FCB, 6.4.4.2 p.25
    bool frameCountBit = frameCountBitAfterRepeatLimit(endedFrameCountBit);
    REQUIRE(frameCountBit != endedFrameCountBit);

    // A late ACK of the ended service finds no waiting frame (resetTx(), app_main.cpp:77) and keeps the FCB
    frameCountBit = frameCountBitAfterAck(frameCountBit, NoFrameWaiting);
    REQUIRE(frameCountBit != endedFrameCountBit);
}

TEST_CASE("A L_Data.con waits for the ACK of the sent L_Data.ind", "[ft12_protocol]")
{
    const uint8_t conUserData = GENERATE(ReadUserData, LongestUserData);
    const FtFrameLength indFrame = VARIABLE_FRAME_HEADER_LENGTH + IndUserData;
    const FtFrameLength conFrame = VARIABLE_FRAME_HEADER_LENGTH + conUserData;
    // FCB of the L_Data.ind in the HIL 708, control field F3, KNX Spec. 3.0 3/6/2 6.4.4.2 p.25
    const bool indFrameCountBit = true;

    // The L_Data.req comes while the L_Data.ind waits for its ACK; both directions run at the same time, so its ACK
    // goes at once, 3/6/2 6.4.5.1 p.26. Its L_Data.con must wait until the service of the L_Data.ind ends, 6.4.5.2 p.26
    REQUIRE(receivedFrameAccepted(NoFrameHeld, NewFrame));
    REQUIRE(newFrameWaits(indFrame));

    // While the L_Data.con waits, a further frame finds no room for its response and gets no ACK, 6.4.5.2 p.27
    REQUIRE_FALSE(receivedFrameAccepted(conUserData, NewFrame));

    // The ACK of the L_Data.ind ends its service (resetTx(), app_main.cpp:77), the L_Data.con is a new service with
    // the other FCB, 6.4.5.3 p.27
    bool frameCountBit = frameCountBitAfterAck(indFrameCountBit, indFrame);
    REQUIRE_FALSE(newFrameWaits(NoFrameWaiting));
    const bool conFrameCountBit = frameCountBit;
    REQUIRE(conFrameCountBit != indFrameCountBit);

    // After the ACK of the L_Data.con the next new frame has the other FCB again: F3, D3, F3. A late second ACK finds
    // no waiting frame and keeps it
    frameCountBit = frameCountBitAfterAck(frameCountBit, conFrame);
    REQUIRE(frameCountBit == indFrameCountBit);
    frameCountBit = frameCountBitAfterAck(frameCountBit, NoFrameWaiting);
    REQUIRE(frameCountBit == indFrameCountBit);
}

TEST_CASE("A L_Data.con waits until the L_Data.ind reaches the repeat limit", "[ft12_protocol]")
{
    const uint8_t conUserData = GENERATE(ReadUserData, LongestUserData);
    const FtFrameLength indFrame = VARIABLE_FRAME_HEADER_LENGTH + IndUserData;
    const FtFrameLength conFrame = VARIABLE_FRAME_HEADER_LENGTH + conUserData;
    // FCB of the L_Data.ind in the HIL 708, control field F3, KNX Spec. 3.0 3/6/2 6.4.4.2 p.25
    const bool indFrameCountBit = true;

    // No ACK comes for the L_Data.ind. Its repetitions keep the waiting frame (sendFt12RepeatedFrame(), app_main.cpp),
    // so the L_Data.con waits until the service ends after FT12_REPEAT_LIMIT repetitions, 3/6/2 6.4.5.2 p.27
    REQUIRE(receivedFrameAccepted(NoFrameHeld, NewFrame));
    REQUIRE(newFrameWaits(indFrame));

    // The L_Data.con is a new service with the other FCB, 6.4.4.2 p.25
    bool frameCountBit = frameCountBitAfterRepeatLimit(indFrameCountBit);
    REQUIRE_FALSE(newFrameWaits(NoFrameWaiting));
    REQUIRE(frameCountBit != indFrameCountBit);

    // After the ACK of the L_Data.con the next new frame has the FCB of the L_Data.ind again; a late ACK keeps it
    frameCountBit = frameCountBitAfterAck(frameCountBit, conFrame);
    REQUIRE(frameCountBit == indFrameCountBit);
    frameCountBit = frameCountBitAfterAck(frameCountBit, NoFrameWaiting);
    REQUIRE(frameCountBit == indFrameCountBit);
}

TEST_CASE("The ACK time-out runs from the end of the sent frame", "[ft12_protocol]")
{
    const FtFrameLength readFrame = VARIABLE_FRAME_HEADER_LENGTH + ReadUserData;
    const FtFrameLength longFrame = VARIABLE_FRAME_HEADER_LENGTH + LongAckTimeoutUserData;

    // The time-out starts when serial.write() returns, app_main.cpp sendFt12withAckWaiting(); the whole frame may still
    // wait in the transmit buffer. The exchange time-out runs from the end of the frame, 3/6/2 6.4.8 p.29
    REQUIRE(ackTimeoutMs(readFrame, BaudRate, ExchangeTimeoutMs) == ReadAckTimeoutMs);
    REQUIRE(ackTimeoutMs(longFrame, BaudRate, ExchangeTimeoutMs) == LongAckTimeoutMs);
}

TEST_CASE("A repetition of the processed L_Data.req gets its ACK while the L_Data.con is held", "[ft12_protocol]")
{
    // FCB of the L_Data.req L 255 in the HIL 719 (12.684 s), control field 53, KNX Spec. 3.0 3/6/2 6.4.4.2 p.25
    const bool reqFrameCountBit = false;
    const uint8_t heldConUserData = LongestUserData;

    // The other side repeats the frame with the same FCB and so the same checksum, 3/6/2 6.4.5.3 p.27. It gets its ACK
    // again, although the L_Data.con of the L_Data.req waits; processVariableFrame() drops it (app_main.cpp)
    const bool repetition = repeatedFrame(reqFrameCountBit, ReqCheckSum, reqFrameCountBit, ReqCheckSum);
    REQUIRE(repetition);
    REQUIRE(receivedFrameAccepted(heldConUserData, repetition));

    // A new frame has the other FCB (control field 73, HIL 719 14.686 s) and the checksum changes with it; it finds no
    // room for its response and gets no ACK, 6.4.5.2 p.27
    const uint8_t newCheckSum = ReqCheckSum + FrameCountBitMask;
    const bool newFrame = repeatedFrame(!reqFrameCountBit, newCheckSum, reqFrameCountBit, ReqCheckSum);
    REQUIRE_FALSE(newFrame);
    REQUIRE_FALSE(receivedFrameAccepted(heldConUserData, newFrame));

    // Same FCB with another checksum is another frame; after a reset no frame was processed (app_main.cpp reset())
    REQUIRE_FALSE(repeatedFrame(reqFrameCountBit, newCheckSum, reqFrameCountBit, ReqCheckSum));
    REQUIRE_FALSE(repeatedFrame(reqFrameCountBit, ReqCheckSum, reqFrameCountBit, InvalidCheckSum));
    REQUIRE(receivedFrameAccepted(NoFrameHeld, NewFrame));
    REQUIRE_FALSE(receivedFrameAccepted(heldConUserData, NewFrame));
    REQUIRE(receivedFrameAccepted(heldConUserData, Repetition));
}

TEST_CASE("A repetition of a processed frame is recognised after the end of its reception",
          "[ft12_protocol]")
{
    // L_Data.req L 255 of the HIL 719 (12.684 s), control field 53 (FCB 0), KNX Spec. 3.0 3/6/2 6.4.4.2 p.25
    const bool reqFrameCountBit = false;
    const uint8_t heldConUserData = LongestUserData;
    const uint8_t otherCheckSum = ReqCheckSum + FrameCountBitMask;

    // app_main.cpp: processVariableFrame() processes the frame, then resetRx() ends its reception
    Ft12ReceiveState state;
    state.processed(reqFrameCountBit, ReqCheckSum);
    state.frameEnded();

    // The repetition (same FCB and checksum, 3/6/2 6.4.5.3 p.27) gets its ACK with and without a held frame and is
    // dropped by processVariableFrame(), so the L_Data.req does not go to the bus twice
    const bool repetition = state.repeated(reqFrameCountBit, ReqCheckSum);
    REQUIRE(repetition);
    REQUIRE(receivedFrameAccepted(NoFrameHeld, repetition));
    REQUIRE(receivedFrameAccepted(heldConUserData, repetition));
    state.frameEnded();
    REQUIRE(state.repeated(reqFrameCountBit, ReqCheckSum));

    // Same FCB with another checksum is a new frame, it is processed; with a held frame it gets no ACK, 6.4.5.2 p.27
    const bool newFrame = state.repeated(reqFrameCountBit, otherCheckSum);
    REQUIRE_FALSE(newFrame);
    REQUIRE_FALSE(receivedFrameAccepted(heldConUserData, newFrame));

    // The reset of the remote link forgets the processed frame, 6.4.6 (app_main.cpp reset())
    state.reset();
    REQUIRE_FALSE(state.repeated(reqFrameCountBit, ReqCheckSum));
}

TEST_CASE("A long frame is written to the serial port in parts that fit into the transmit buffer",
          "[ft12_protocol]")
{
    // L_Data.con L 14 and L 255 of the HIL 719 (12.684 s); 127 and 128 octets are the limits of the transmit buffer
    const FtFrameLength frameLength = GENERATE(FtFrameLength(VARIABLE_FRAME_HEADER_LENGTH + ReadUserData),
                                               FtFrameLength(FT12_TRANSMIT_BUFFER_CAPACITY),
                                               FtFrameLength(FT12_TRANSMIT_BUFFER_CAPACITY + 1),
                                               FtFrameLength(VARIABLE_FRAME_HEADER_LENGTH + LongestUserData));

    // Each part fits into the empty transmit buffer. Serial::write() of the sblib also starts the idle transmitter
    // when the transmit buffer is full; with an older sblib the L_Data.con of the HIL 719 waited for the next received
    // byte
    FtFrameLength writtenLength = 0;
    while (writtenLength < frameLength)
    {
        const FtFrameLength chunkLength = transmitChunkLength(frameLength - writtenLength);
        REQUIRE(chunkLength > 0);
        REQUIRE(chunkLength <= FT12_TRANSMIT_BUFFER_CAPACITY);
        writtenLength += chunkLength;
    }
    REQUIRE(writtenLength == frameLength);
}

TEST_CASE("The octets received while the transmit buffer waits count the part of the frame that does not fit",
          "[ft12_protocol]")
{
    // writeFrame() waits for the part beyond the transmit buffer (sblib Serial::write(const uint8_t*, uint32_t)),
    // serial.flush() for the frame and the ACK in the transmit buffer (sblib Serial::flush()); 127 and 128 octets are
    // the limits of the transmit buffer
    constexpr uint16_t readFrameLength = VARIABLE_FRAME_HEADER_LENGTH + ReadUserData;
    constexpr uint16_t octetsBeforeTheWait = 2;
    const auto [frameLength, waitOctets] = GENERATE_COPY(
        table<uint16_t, uint16_t>({{readFrameLength, readFrameLength + 1},
                                   {FT12_TRANSMIT_BUFFER_CAPACITY, FT12_TRANSMIT_BUFFER_CAPACITY + 1},
                                   {FT12_TRANSMIT_BUFFER_CAPACITY + 1, FT12_TRANSMIT_BUFFER_CAPACITY + 1},
                                   {LongestFrameLength, LongestFrameWaitOctets}}));
    REQUIRE(octetsReceivedWhileTransmitWaits(frameLength) == waitOctets + octetsBeforeTheWait);
}

TEST_CASE("The receive buffer takes the octets up to its capacity", "[ft12_protocol]")
{
    // A RingBuffer holds one octet less than its size (sblib RingBuffer::full())
    REQUIRE(FT12_RECEIVE_BUFFER_CAPACITY == FT12_RECEIVE_BUFFER_SIZE - 1);
    REQUIRE(receiveBufferTakes(FT12_RECEIVE_BUFFER_CAPACITY));
    REQUIRE_FALSE(receiveBufferTakes(FT12_RECEIVE_BUFFER_CAPACITY + 1));
}

TEST_CASE("The receive buffer takes all octets that arrive while the longest frame is written", "[ft12_protocol]")
{
    // In the cEMI mode a L_Data.con L 255 waits 134 octet times in writeFrame(), while the other side may send a frame
    // of the same length (KNX Spec. 3.0 3/6/2 6.4.5.1 p.26, both directions run at the same time); 128 octets of the
    // receive buffer were too few. In the EMI mode the frame fits into the transmit buffer.
    REQUIRE(receiveBufferTakes(octetsReceivedWhileTransmitWaits(LongestFrameLength)));
}

#if !defined(FT12_CEMI)
TEST_CASE("The PEI_Switch.req sequence of knxd switches the transport layer off", "[ft12_protocol]")
{
    uint8_t systemStatus = KnxdSystemStatus;
    REQUIRE(peiSwitchSystemStatus(KnxdNormalMode, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE(systemStatus == KnxdSystemStatus);

    // System status 00h keeps the system status, the Network Layer redirected to the PEI is the Data Link Layer mode.
    // Without the transport layer the bus passes every correct telegram to the PC (sblib Bus::handleTelegram()).
    REQUIRE(peiSwitchSystemStatus(KnxdLinkLayerMode, PEI_SWITCH_PAYLOAD_LENGTH, systemStatus));
    REQUIRE((systemStatus & BCU_STATUS_TRANSPORT_LAYER) == 0);
    // The link layer stays in the normal mode and acknowledges telegrams to the own address (sblib
    // Bus::handleTelegram())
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
    // bit the bus sends no acknowledge (sblib Bus::handleTelegram()); the telegrams come as L_Data.ind, not as
    // L_Busmon.ind.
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
#endif

#if defined(FT12_CEMI)
TEST_CASE("The cEMI module starts without transport layer", "[ft12_protocol]")
{
    // Without the transport layer the bus passes every correct telegram to the PC (sblib Bus::handleTelegram()). The
    // link layer stays in the normal mode and acknowledges telegrams to the own address (sblib Bus::handleTelegram()).
    REQUIRE((INITIAL_SYSTEM_STATUS & BCU_STATUS_TRANSPORT_LAYER) == 0);
    REQUIRE((INITIAL_SYSTEM_STATUS & BCU_STATUS_LINK_LAYER) != 0);
    REQUIRE(INITIAL_SYSTEM_STATUS == CemiInitialSystemStatus);
}
#else
TEST_CASE("The EMI module starts with transport layer", "[ft12_protocol]")
{
    // knxd switches it off with its PEI_Switch.req, see above
    REQUIRE(INITIAL_SYSTEM_STATUS == KnxdSystemStatus);
}
#endif
