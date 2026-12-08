/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <ft12_protocol.h>

#include <catch.hpp>

namespace
{

// FT1.2 user data lengths L of the frames, KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23; L 253 and 254 were followed by a lost
// L_Data.con in the HIL 676, L 248 was not, because its following frame was repeated as well
constexpr uint8_t LongUserData248 = 248;
constexpr uint8_t LongUserData252 = 252;
constexpr uint8_t LongUserData253 = 253;
constexpr uint8_t LongUserData255 = VARIABLE_FRAME_USER_DATA_LENGTH_MAX;
constexpr uint8_t ShortUserData = 15;                //!< The following frame gw14 in the HIL 676
constexpr uint8_t ReadUserData = 14;                 //!< L_Data.req/con of the Memory_Read read63 in the HIL 676
constexpr FtFrameLength NoFrameWaiting = 0;          //!< ftFrameOutBufferLength after resetTx(), app_main.cpp:77

constexpr uint32_t BaudRate = 19200;                 //!< FT12_BAUD_RATE in config.h:23
constexpr uint32_t CharacterBits = 1 + 8 + 1 + 1;    //!< Start, 8 data, even parity, stop, 3/6/2 6.4.2 p.22
constexpr uint32_t ExchangeTimeoutMs = 54;           //!< ft12ExchangeTimeoutMs in app_main.cpp:34, 2 x 27 ms

/** Time in milliseconds from the first to the end of the last octet of a frame, rounded up */
uint32_t transmissionMs(const FtFrameLength frameLength)
{
    return (frameLength * CharacterBits * 1000 + BaudRate - 1) / BaudRate;
}

} // namespace

TEST_CASE("The ACK of a repeated frame does not alternate the frame count bit again", "[ft12_protocol]")
{
    const uint8_t longUserData = GENERATE(LongUserData248, LongUserData252, LongUserData253, LongUserData255);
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

TEST_CASE("A service that ends at the repeat limit alternates the frame count bit", "[ft12_protocol][!shouldfail]")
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

TEST_CASE("The ACK time-out runs from the end of the sent frame", "[ft12_protocol]")
{
    const uint8_t userData = GENERATE(ReadUserData, LongUserData253);
    const FtFrameLength frame = VARIABLE_FRAME_HEADER_LENGTH + userData;

    // The time-out starts when serial.write() returns, app_main.cpp sendFt12withAckWaiting(); the whole frame may still
    // wait in the transmit buffer. The exchange time-out runs from the end of the frame, 3/6/2 6.4.8 p.29
    REQUIRE(ackTimeoutMs(frame, BaudRate, ExchangeTimeoutMs) == transmissionMs(frame) + ExchangeTimeoutMs);
}
