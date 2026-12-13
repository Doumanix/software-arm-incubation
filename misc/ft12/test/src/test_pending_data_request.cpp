/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <pending_data_request.h>

#include <catch.hpp>

#include <algorithm>
#include <vector>

namespace
{

using Data = std::vector<uint8_t>;

// Control fields of the L_Data.req A, B, C in the HIL 779 (R2, 8.766 s, 8.925 s, 9.077 s): DIR 0, PRM 1, FCV 1,
// SEND_UDAT 03h, FCB 1, 0, 1, KNX Spec. 3.0 3/6/2 6.4.4.2 p.25
constexpr uint8_t ControlFieldFcb1 = 0x73;
constexpr uint8_t ControlFieldFcb0 = 0x53;

// Message codes, the same in EMI 2 and cEMI, KNX Spec. 3.0 3/6/3 Table 1 p.7ff, 4.1.3.2 p.60
constexpr uint8_t LDataReq = 0x11;
constexpr uint8_t MPropReadReq = 0xfc;        //!< cEMI local device management, 3/6/3 4.1.7 p.105ff
constexpr uint8_t PeiIdentifyReq = 0xa7;      //!< EMI 2, 3/6/3 3.3.9.5 p.56

#if defined(FT12_CEMI)
// cEMI L_Data.req without additional information, standard frame, low priority, group address 0/0/100, A_GroupValue_
// Write with the value 1, 2, 3, KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.76f, 4.1.5.3.3 p.78
const Data ReqA { LDataReq, 0x00, 0xbc, 0xe0, 0x00, 0x00, 0x00, 0x64, 0x01, 0x00, 0x81 };
const Data ReqB { LDataReq, 0x00, 0xbc, 0xe0, 0x00, 0x00, 0x00, 0x64, 0x01, 0x00, 0x82 };
const Data ReqC { LDataReq, 0x00, 0xbc, 0xe0, 0x00, 0x00, 0x00, 0x64, 0x01, 0x00, 0x83 };
// Start of the L_Data.req L 255 of the HIL 779 (8.766 s): extended frame (Ctrl1 3C), 0/0/100, L F4h, TPCI 00, APCI 80;
// the cEMI message fills the longest FT1.2 frame (FT_FRAME_SIZE, ft12_protocol.h)
const Data LongestReqStart { LDataReq, 0x00, 0x3c, 0xe0, 0x00, 0x00, 0x00, 0x64, 0xf4, 0x00, 0x80 };
// M_PropRead.req PID_COMM_MODE (52) of the cEMI server object (8), instance 1, one element from 1: MC, IOT (2), OI,
// PID, NoE/SIx (2), 3/6/3 4.1.7.3.1 p.105, 4.1.7.3.2 p.106
const Data OtherMessage { MPropReadReq, 0x00, 0x08, 0x01, 0x34, 0x10, 0x01 };
#else
// EMI 2 L_Data.req: control (low priority), unused source, group address 0/0/100, AT 1, hop count 6, LG 1,
// A_GroupValue_Write with the value 1, 2, 3, KNX Spec. 3.0 3/6/3 3.3.4.2 p.21
const Data ReqA { LDataReq, 0x0c, 0x00, 0x00, 0x00, 0x64, 0xe1, 0x00, 0x81 };
const Data ReqB { LDataReq, 0x0c, 0x00, 0x00, 0x00, 0x64, 0xe1, 0x00, 0x82 };
const Data ReqC { LDataReq, 0x0c, 0x00, 0x00, 0x00, 0x64, 0xe1, 0x00, 0x83 };
// EMI 2 L_Data.req with LG 15 (octet 7 EFh), TPCI 00, APCI 80; it fills the longest FT1.2 frame of L 24
// (ft12_protocol.h)
const Data LongestReqStart { LDataReq, 0x0c, 0x00, 0x00, 0x00, 0x64, 0xef, 0x00, 0x80 };
// PEI_Identify.req has only the message code, 3/6/3 3.3.9.5 p.56
const Data OtherMessage { PeiIdentifyReq };
#endif

constexpr bool NewFrame = false;              //!< The received frame is not a repetition
constexpr bool Repetition = true;             //!< The received frame repeats the last processed or stored frame
constexpr bool SendBufferFree = true;         //!< The previous telegram is on the bus
constexpr bool SendBufferBusy = false;        //!< The previous telegram still waits for the bus
constexpr uint8_t NoFrameHeld = 0;            //!< No frame waits in ftFrameOut (app_main.cpp:65)
constexpr uint8_t HeldIndUserData = 14;       //!< A L_Data.ind of L 14 waits in ftFrameOut for the end of a service
constexpr bool NoFrameInReception = false;    //!< ftFrameType == FT_NONE in app_main.cpp loop()
constexpr bool FrameInReception = true;       //!< A frame is being received (ftFrameType != FT_NONE)

/**
 * FT1.2 variable frame: start, L, L, start, control field, user data, checksum, end; L counts the control field and the
 * user data, KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23
 */
Data variableFrame(const uint8_t controlField, const Data& message)
{
    const auto userDataLength = static_cast<uint8_t>(message.size() + 1);
    Data frame { FT_VARIABLE_START, userDataLength, userDataLength, FT_VARIABLE_START, controlField };
    frame.insert(frame.end(), message.begin(), message.end());
    frame.push_back(calcCheckSum(frame.data(), userDataLength));
    frame.push_back(FT_END);
    return frame;
}

DataRequestAction receive(const PendingDataRequest& pending, const Data& frame, const bool repetition,
                          const bool sendBufferFree, const uint8_t heldUserDataLength)
{
    return pending.received(frame.data(), static_cast<FtFrameLength>(frame.size()), repetition, sendBufferFree,
                            heldUserDataLength);
}

bool store(PendingDataRequest& pending, const Data& frame)
{
    return pending.store(frame.data(), static_cast<FtFrameLength>(frame.size()));
}

bool stored(const PendingDataRequest& pending, const Data& frame)
{
    return (pending.frameLength() == frame.size()) && std::equal(frame.begin(), frame.end(), pending.frame());
}

} // namespace

TEST_CASE("A L_Data.req waits in the store while the send buffer is busy", "[PendingDataRequest][!shouldfail]")
{
    PendingDataRequest pending;
    const Data reqA = variableFrame(ControlFieldFcb1, ReqA);
    const Data reqB = variableFrame(ControlFieldFcb0, ReqB);

    // A finds the send buffer free and is processed at once, as before
    REQUIRE(receive(pending, reqA, NewFrame, SendBufferFree, NoFrameHeld) == DataRequestAction::Accept);

    // B comes while A waits for the bus (HIL 779): it gets its ACK and waits in the store, so that loop() keeps reading
    // the serial port; 3/6/3 4.1.5.1 p.75, the cEMI Server has a receive buffer for one or more frames
    REQUIRE(receive(pending, reqB, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Store);
    REQUIRE(store(pending, reqB));
    REQUIRE(stored(pending, reqB));
    REQUIRE_FALSE(pending.processNow(SendBufferBusy, NoFrameHeld, NoFrameInReception));

    // Its L_Data.con needs ftFrameOut, which a held frame still occupies (app_main.cpp sendVariableFrame())
    REQUIRE_FALSE(pending.processNow(SendBufferFree, HeldIndUserData, NoFrameInReception));

    // B is processed once, as soon as the send buffer is free
    REQUIRE(pending.processNow(SendBufferFree, NoFrameHeld, NoFrameInReception));
    pending.release();
    REQUIRE_FALSE(pending.processNow(SendBufferFree, NoFrameHeld, NoFrameInReception));
}

TEST_CASE("A further L_Data.req gets no ACK while the stored one cannot go", "[PendingDataRequest][!shouldfail]")
{
    PendingDataRequest pending;
    const Data reqB = variableFrame(ControlFieldFcb0, ReqB);
    const Data reqC = variableFrame(ControlFieldFcb1, ReqC);
    REQUIRE(receive(pending, reqB, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Store);
    REQUIRE(store(pending, reqB));

    // The store is full: no ACK, the other side repeats C, KNX Spec. 3.0 3/6/2 6.4.5.2 p.27 ("unable to accept ...
    // nothing"); also with a free send buffer while a held frame keeps B back, B goes first, 3/6/3 4.1.5.1 p.75 (FIFO)
    REQUIRE(receive(pending, reqC, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Reject);
    REQUIRE(receive(pending, reqC, NewFrame, SendBufferFree, HeldIndUserData) == DataRequestAction::Reject);

    // A full store does not take a second frame
    REQUIRE_FALSE(store(pending, reqC));
    REQUIRE(stored(pending, reqB));
}

TEST_CASE("A L_Data.req that comes when the stored one can go is stored after it", "[PendingDataRequest][!shouldfail]")
{
    PendingDataRequest pending;
    const Data reqB = variableFrame(ControlFieldFcb0, ReqB);
    const Data reqC = variableFrame(ControlFieldFcb1, ReqC);
    REQUIRE(receive(pending, reqB, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Store);
    REQUIRE(store(pending, reqB));

    // The repeated C comes when A is on the bus (store full, send buffer free, no frame held). C gets its ACK at once,
    // not behind the L_Data.con of B, which would take up to 150 ms (L 255) against EXCHANGE_TIMEOUT of ca. 510 bits,
    // 3/6/2 6.4.8 p.29 (QC 820 Q1)
    REQUIRE(receive(pending, reqC, NewFrame, SendBufferFree, NoFrameHeld) == DataRequestAction::ProcessStoredThenStore);

    // After the ACK B is processed first without asking the send buffer again (app_main.cpp) and takes it, then C
    // waits in the store, 3/6/3 4.1.5.1 p.75 (FIFO)
    REQUIRE(stored(pending, reqB));
    pending.release();
    REQUIRE(store(pending, reqC));
    REQUIRE(stored(pending, reqC));
    REQUIRE_FALSE(pending.processNow(SendBufferBusy, NoFrameHeld, NoFrameInReception));
    REQUIRE(pending.processNow(SendBufferFree, NoFrameHeld, NoFrameInReception));
    pending.release();
    REQUIRE_FALSE(pending.processNow(SendBufferFree, NoFrameHeld, NoFrameInReception));
}

TEST_CASE("The stored L_Data.req waits while a frame is being received", "[PendingDataRequest][!shouldfail]")
{
    PendingDataRequest pending;
    const Data reqB = variableFrame(ControlFieldFcb0, ReqB);
    const Data reqC = variableFrame(ControlFieldFcb1, ReqC);
    REQUIRE(receive(pending, reqB, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Store);
    REQUIRE(store(pending, reqB));

    // A ends while a repetition of C is being received. The L_Data.con of B (up to 261 octets) would hold the ACK of
    // C back far beyond EXCHANGE_TIMEOUT, 3/6/2 6.4.8 p.29 (QC 820 Q4): B waits
    REQUIRE_FALSE(pending.processNow(SendBufferFree, NoFrameHeld, FrameInReception));

    // When C is complete, its ACK goes first and B after it
    REQUIRE(receive(pending, reqC, NewFrame, SendBufferFree, NoFrameHeld) == DataRequestAction::ProcessStoredThenStore);

    // Without a frame in reception B goes at the end of loop()
    REQUIRE(pending.processNow(SendBufferFree, NoFrameHeld, NoFrameInReception));
}

TEST_CASE("After the decision to store a L_Data.req the store takes it", "[PendingDataRequest][!shouldfail]")
{
    const bool sendBufferFree = GENERATE(SendBufferFree, SendBufferBusy);
    const uint8_t heldUserDataLength = GENERATE(NoFrameHeld, HeldIndUserData);
    PendingDataRequest pending;
    const Data reqB = variableFrame(ControlFieldFcb0, ReqB);
    const Data reqC = variableFrame(ControlFieldFcb1, ReqC);

    // An empty store takes B (Store)
    REQUIRE(receive(pending, reqB, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Store);
    REQUIRE(store(pending, reqB));

    // received() is asked once with one answer of sendBufferFree (app_main.cpp); a bus acknowledge that the receive
    // interrupt starts during the ACK changes Bus::sendingFrame(), but not the decision (QC 820 Q5). Store and
    // ProcessStoredThenStore never end with an acknowledged L_Data.req that finds the store full
    const DataRequestAction action = receive(pending, reqC, NewFrame, sendBufferFree, heldUserDataLength);
    if (action == DataRequestAction::ProcessStoredThenStore)
    {
        REQUIRE(stored(pending, reqB));
        pending.release();
    }
    if ((action == DataRequestAction::Store) || (action == DataRequestAction::ProcessStoredThenStore))
    {
        REQUIRE(store(pending, reqC));
        REQUIRE(stored(pending, reqC));
    }
    else
    {
        // Without the ACK C is not stored, B stays
        REQUIRE(action == DataRequestAction::Reject);
        REQUIRE_FALSE(store(pending, reqC));
        REQUIRE(stored(pending, reqB));
    }
}

TEST_CASE("A repetition of a stored L_Data.req is not stored a second time", "[PendingDataRequest][!shouldfail]")
{
    PendingDataRequest pending;
    const Data reqB = variableFrame(ControlFieldFcb0, ReqB);
    REQUIRE(receive(pending, reqB, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Store);
    REQUIRE(store(pending, reqB));

    // The ACK of B was lost, the other side repeats B with the same FCB, 3/6/2 6.4.5.3 p.27. The repetition gets its
    // ACK again and is dropped by processVariableFrame() (app_main.cpp); B stays stored once
    REQUIRE(receive(pending, reqB, Repetition, SendBufferBusy, NoFrameHeld) == DataRequestAction::Accept);
    REQUIRE(receive(pending, reqB, Repetition, SendBufferFree, NoFrameHeld) == DataRequestAction::Accept);
    REQUIRE(stored(pending, reqB));
    REQUIRE(pending.processNow(SendBufferFree, NoFrameHeld, NoFrameInReception));
    pending.release();

    // A repetition after B went to the bus is dropped as well, it is not stored again
    REQUIRE(receive(pending, reqB, Repetition, SendBufferBusy, NoFrameHeld) == DataRequestAction::Accept);
    REQUIRE_FALSE(pending.processNow(SendBufferFree, NoFrameHeld, NoFrameInReception));
}

TEST_CASE("Other messages are accepted while a L_Data.req waits in the store", "[PendingDataRequest][!shouldfail]")
{
    PendingDataRequest pending;
    const Data reqB = variableFrame(ControlFieldFcb0, ReqB);
    const Data other = variableFrame(ControlFieldFcb1, OtherMessage);
    REQUIRE(receive(pending, reqB, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Store);
    REQUIRE(store(pending, reqB));

    // A request that is not yet confirmed does not block further requests, e.g. local device management, KNX Spec. 3.0
    // 3/6/3 4.1.5.1 p.75; they do not need the send buffer of the bus
    REQUIRE(receive(pending, other, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Accept);
    REQUIRE(receive(pending, other, NewFrame, SendBufferFree, NoFrameHeld) == DataRequestAction::Accept);
    REQUIRE(stored(pending, reqB));
}

TEST_CASE("A reset of the remote link deletes the stored L_Data.req", "[PendingDataRequest][!shouldfail]")
{
    PendingDataRequest pending;
    const Data reqB = variableFrame(ControlFieldFcb0, ReqB);
    const Data reqA = variableFrame(ControlFieldFcb1, ReqA);
    REQUIRE(receive(pending, reqB, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Store);
    REQUIRE(store(pending, reqB));

    // The secondary station deletes the messages in its buffer, KNX Spec. 3.0 3/6/2 6.4.6 p.27 (app_main.cpp reset())
    pending.reset();
    REQUIRE(pending.frameLength() == 0);
    REQUIRE_FALSE(pending.processNow(SendBufferFree, NoFrameHeld, NoFrameInReception));
    REQUIRE(receive(pending, reqA, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Store);
    REQUIRE(store(pending, reqA));
}

TEST_CASE("The longest L_Data.req is stored, a frame without message code is not",
          "[PendingDataRequest][!shouldfail]")
{
    PendingDataRequest pending;

    // L 255 (cEMI) or 24 (EMI) fills FT_FRAME_SIZE in the cEMI mode and the store is copied completely
    Data longestReq = LongestReqStart;
    longestReq.resize(VARIABLE_FRAME_USER_DATA_LENGTH_MAX - 1); // without the control field
    const Data longest = variableFrame(ControlFieldFcb0, longestReq);
    REQUIRE(longest[1] == VARIABLE_FRAME_USER_DATA_LENGTH_MAX);
#if defined(FT12_CEMI)
    REQUIRE(longest.size() == FT_FRAME_SIZE);
#endif
    REQUIRE(receive(pending, longest, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Store);
    REQUIRE(store(pending, longest));
    REQUIRE(stored(pending, longest));
    pending.release();

    // L 1 has only the control field and no message code, 3/6/2 6.4.3.3.1 p.23; processVariableFrame() handles it as
    // before
    const Data tooShort = variableFrame(ControlFieldFcb1, Data {});
    REQUIRE(receive(pending, tooShort, NewFrame, SendBufferBusy, NoFrameHeld) == DataRequestAction::Accept);
}
