/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <ft12_protocol.h>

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
