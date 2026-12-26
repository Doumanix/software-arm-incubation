/**************************************************************************//**
 * @file   cemi_frame.h
 * @brief  Conversion between cEMI messages and KNX TP1 telegrams for the cEMI mode of the ft12 (build option
 *         FT12_CEMI). Without hardware access, so that it can be tested on the host.
 ******************************************************************************/

/*
 This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License version 3 as
 published by the Free Software Foundation.
 ---------------------------------------------------------------------------*/

#ifndef FT12_CEMI_FRAME_H_
#define FT12_CEMI_FRAME_H_

#include "ft12_protocol.h"
#include <sblib/eib/bcu_const.h>
#include <cstdint>

/**
 * Octets of a cEMI L_Data message without the APDU: message code, additional info length, control field 1 and 2,
 * source address (2), destination address (2), length, TPCI.
 * @note KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.76 Basic frame structure for L_Data messages
 */
constexpr uint8_t CEMI_L_DATA_HEADER_LENGTH = 10;

/**
 * Index of the message code (MC) in a cEMI message.
 * @note KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.76 Basic frame structure for L_Data messages
 */
constexpr uint8_t CEMI_MESSAGE_CODE_INDEX = 0;

/**
 * Longest cEMI message in a FT1.2 frame: the user data of the variable frame without its control field.
 * @note KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23f Frame format; length up to 255 is the deviation of the cEMI mode
 */
constexpr uint8_t CEMI_MAX_LENGTH = VARIABLE_FRAME_USER_DATA_LENGTH_MAX - CONTROL_FIELD_LENGTH;

/** Longest APDU (octets after the TPCI octet) of a cEMI L_Data message in a FT1.2 frame: 254 - 10 = 244 */
constexpr uint8_t CEMI_MAX_APDU_LENGTH = CEMI_MAX_LENGTH - CEMI_L_DATA_HEADER_LENGTH;

static_assert(SBLIB_MAX_APDU_LENGTH >= CEMI_MAX_APDU_LENGTH,
              "the telegram buffers of the sblib must hold the longest APDU of a cEMI L_Data message");

// Control field 1 (Ctrl1) of a cEMI L_Data message, KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.76f
constexpr uint8_t CEMI_CTRL1_FRAME_TYPE_STANDARD_Msk = 0x80; //!< FT: 1 standard frame, 0 extended frame
constexpr uint8_t CEMI_CTRL1_NOT_REPEATED_Msk = 0x20;        //!< R: 1 do not repeat (.req) / not repeated (.ind)
constexpr uint8_t CEMI_CTRL1_BROADCAST_Msk = 0x10;           //!< SB: 1 broadcast, 0 system broadcast (TP1: don't care)
constexpr uint8_t CEMI_CTRL1_PRIORITY_Pos = 2;               //!< Position of the priority
constexpr uint8_t CEMI_CTRL1_PRIORITY_Msk = 0x03 << CEMI_CTRL1_PRIORITY_Pos; //!< P: priority
constexpr uint8_t CEMI_CTRL1_CONFIRM_ERROR_Msk = 0x01;       //!< C: error in L_Data.con

// Control field 2 (Ctrl2) of a cEMI L_Data message, KNX Spec. 3.0 3/6/3 4.1.5.3.2 p.77
constexpr uint8_t CEMI_CTRL2_GROUP_ADDRESS_Msk = 0x80;       //!< Destination address type: 1 group address
constexpr uint8_t CEMI_CTRL2_HOP_COUNT_Pos = 4;              //!< Position of the hop count
constexpr uint8_t CEMI_CTRL2_HOP_COUNT_Msk = 0x07 << CEMI_CTRL2_HOP_COUNT_Pos; //!< Hop count 0..7
constexpr uint8_t CEMI_CTRL2_EXTENDED_FRAME_FORMAT_Msk = 0x0f; //!< EFF: 0000b standard and long frames, 01xxb LTE

/**
 * Converts cEMI messages from and to KNX TP1 telegrams and answers the local device management.
 *
 * A cEMI message starts with the message code at cemi[0]. A KNX telegram is the LPDU without the checksum, in the
 * standard or in the extended frame format (KNX Spec. 3.0 3/2/2 2.2.4, 2.2.5).
 */
class CemiFrame
{
public:
    /**
     * @brief Build an L_Data.ind from a telegram received from the bus.
     * @details A telegram that is inconsistent or does not fit into a FT1.2 frame (APDU longer than
     *          @ref CEMI_MAX_APDU_LENGTH) is discarded and counted in @ref discardedTelegrams(). The hop count of the
     *          telegram goes unchanged into the control field 2.
     * @param cemi           Buffer for the cEMI message, at least @ref CEMI_MAX_LENGTH octets
     * @param telegram       Received telegram
     * @param telegramLength Length of the telegram without the checksum
     * @return The length of the cEMI message, 0 if the telegram was discarded
     * @note KNX Spec. 3.0 3/6/3 4.1.5.3.5 p.81 L_Data.ind
     */
    uint8_t indicationFromTelegram(uint8_t* cemi, const uint8_t* telegram, uint16_t telegramLength);

    /**
     * @brief Number of telegrams from the bus discarded by @ref indicationFromTelegram().
     */
    [[nodiscard]] uint16_t discardedTelegrams() const { return discarded; }

    /**
     * @brief Check an L_Data.req, before a telegram is built from it.
     * @details The additional information is skipped. Invalid are a wrong length, an APDU longer than
     *          @ref CEMI_MAX_APDU_LENGTH and an extended frame format other than 0000b (LTE).
     * @param cemi       The cEMI message
     * @param cemiLength Length of the cEMI message
     * @return True if @ref telegramFromRequest() may be called
     * @note KNX Spec. 3.0 3/6/3 4.1.5.3.3 p.78 L_Data.req
     */
    [[nodiscard]] static bool isValidRequest(const uint8_t* cemi, uint8_t cemiLength);

    /**
     * @brief Build the telegram to send from a valid L_Data.req.
     * @details initNpdu() of the sblib chooses the frame format by the APDU length: a standard frame up to 15
     *          octets, an extended frame above (KNX Spec. 3.0 3/6/3 4.1.5.2.3 p.75). The address type and the hop
     *          count come unchanged from the control field 2. The source address is the own address, because the
     *          ft12 has a single individual address (3/6/3 4.1.5.3.3 p.78).
     * @param telegram     Buffer for the telegram, at least 8 + APDU length + 1 octets
     * @param cemi         A cEMI message checked with @ref isValidRequest()
     * @param ownAddress   Own individual address
     * @return The length of the telegram without the checksum
     */
    static uint16_t telegramFromRequest(uint8_t* telegram, const uint8_t* cemi, uint16_t ownAddress);

    /**
     * @brief Build an L_Data.con for a telegram sent to the bus.
     * @param cemi     Buffer for the cEMI message, at least @ref CEMI_MAX_LENGTH octets
     * @param telegram The telegram that is sent
     * @return The length of the cEMI message
     * @note KNX Spec. 3.0 3/6/3 4.1.5.3.4 p.80 L_Data.con
     */
    static uint8_t confirmationFromTelegram(uint8_t* cemi, const uint8_t* telegram);

    /**
     * @brief Build a negative L_Data.con for an L_Data.req that is not sent.
     * @param confirmation Buffer for the cEMI message, at least @ref CEMI_MAX_LENGTH octets
     * @param cemi         The L_Data.req
     * @param cemiLength   Length of the L_Data.req
     * @return The length of the confirmation, 0 if the request is too short or its length is wrong (no confirmation)
     */
    static uint8_t negativeConfirmation(uint8_t* confirmation, const uint8_t* cemi, uint8_t cemiLength);

    /**
     * @brief Answer a message of the local device management.
     * @details M_Reset.req is answered with M_Reset.ind. M_PropRead.req and M_PropWrite.req are answered positively
     *          only for PID_COMM_MODE of the cEMI server object with the value Data Link Layer, otherwise negatively.
     *          Other messages are ignored (3/6/3 4.1.3.3 p.60).
     * @param response      Buffer for the response, at least 8 octets
     * @param request       The cEMI message
     * @param requestLength Length of the cEMI message
     * @return The length of the response, 0 for no response
     * @note KNX Spec. 3.0 3/6/3 4.1.7 p.104ff, 4.2.2.4.2 p.115f PID_COMM_MODE
     */
    static uint8_t managementResponse(uint8_t* response, const uint8_t* request, uint8_t requestLength);

private:
    uint16_t discarded = 0; //!< Number of discarded telegrams from the bus
};

#endif /* FT12_CEMI_FRAME_H_ */
