/**************************************************************************//**
 * @addtogroup SBLIB_MAIN_GROUP Main Group Description
 * @defgroup SBLIB_SUB_GROUP_1 Sub Group 1 Description
 * @ingroup SBLIB_MAIN_GROUP
 * @brief   
 * @details 
 *
 *
 * @{
 *
 * @file   ft12_protocol.h
 * @author Darthyson <darth@maptrack.de> Copyright (c) 2022
 ******************************************************************************/

/*
 This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License version 3 as
 published by the Free Software Foundation.
 ---------------------------------------------------------------------------*/

#ifndef FT12_PROTOCOL_H_
#define FT12_PROTOCOL_H_

#include <sblib/eib/bcu_const.h>
#include <cstdint>

#define FT12_EXCHANGE_TIMEOUT_BITS (510)  //!< Time-out for end of exchange in case of SEND/CONFIRM or REQUEST/RESPOND (KNX Spec. 2.1 3/6/2 6.4.8 p.29)
#define FT12_REPEAT_LIMIT (3)             //!< Repeat limit the retransmissions due to transmission errors (KNX Spec. 2.1 3/6/2 6.4.8 p.29)
#define FT12_LINE_IDLE_TIMEOUT_BITS (33)  //!< maximum bit-time between two characters, minimum line idle time before an error is detected

#if !defined(FT12_CEMI)
#define FT_FRAME_SIZE               (32)  //!< Maximum size of FT1.2 frames
#endif

#define FIXED_FRAME_LENGTH (4)            //!< Length of a fixed ft12 frame
#define VARIABLE_FRAME_HEADER_LENGTH (6)  //!< Header length of a variable ft12 frame

/**
 * \brief Index of the EMI message code in a FT1.2 variable frame: start, length, length, start, control field.
 * \note KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23f Frame format
 */
constexpr uint8_t MESSAGE_CODE_INDEX = 5;

/**
 * \brief Index of the length L in a FT1.2 variable frame: start, length, length, start.
 * \note KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23 Frame format
 */
constexpr uint8_t LENGTH_INDEX = 1;

/**
 * \brief Index of the control field in a FT1.2 variable frame: start, length, length, start.
 * \note KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23f Frame format
 */
constexpr uint8_t CONTROL_FIELD_INDEX = 4;

/**
 * \brief Position of the checksum counted back from the end of a FT1.2 variable frame: checksum, end.
 * \note KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23 Frame format
 */
constexpr uint8_t CHECK_SUM_OFFSET_FROM_END = 2;

/**
 * \brief Index of the control field in a FT1.2 fixed frame: start, control field, checksum, end.
 * \note KNX Spec. 3.0 3/6/2 6.4.3.2.1 p.23 Frame format
 */
constexpr uint8_t FIXED_FRAME_CONTROL_FIELD_INDEX = 1;

/**
 * \brief Length of the control field, counted in the user data length L of a FT1.2 variable frame.
 * \note KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23f Frame format
 */
constexpr uint8_t CONTROL_FIELD_LENGTH = 1;

/** 
 * \brief Minimum user data length of a variable frame, including the control field.
 * \note KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23 Frame format
 */
constexpr uint8_t VARIABLE_FRAME_USER_DATA_LENGTH_MIN = 2;

#if defined(FT12_CEMI)
/**
 * \brief Maximum user data length of a variable frame in the cEMI mode, including the control field.
 * \details The length octet allows 255. This deviates on purpose from the range 2..24 of the spec, so that
 *          L_Data_Extended frames fit: control field (1) + cEMI L_Data (10 + APDU length), APDU length up to 244.
 * \note KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23f Frame format
 */
constexpr uint8_t VARIABLE_FRAME_USER_DATA_LENGTH_MAX = 255;

/**
 * \brief Size of the FT1.2 frame buffers in the cEMI mode: start, length, length, start, user data, checksum, end.
 * \note KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23 Frame format
 */
constexpr uint16_t FT_FRAME_SIZE = VARIABLE_FRAME_HEADER_LENGTH + VARIABLE_FRAME_USER_DATA_LENGTH_MAX;

using FtFrameLength = uint16_t; //!< Length of a FT1.2 frame in octets, up to FT_FRAME_SIZE
#else
/**
 * \brief Maximum user data length of a variable frame, including the control field.
 * \note KNX Spec. 3.0 3/6/2 6.4.3.3.1 p.23f Frame format
 */
constexpr uint8_t VARIABLE_FRAME_USER_DATA_LENGTH_MAX = 24;

using FtFrameLength = uint8_t; //!< Length of a FT1.2 frame in octets, up to FT_FRAME_SIZE
#endif

constexpr int16_t InvalidCheckSum = -1;  //!< Invalid checksum

enum class FtError
{
    FT_NO_ERROR = 0,
    FT_TOO_SHORT = 1,
    FT_TOO_LONG = 2,
    FT_INVALID_START = 3,
    FT_INVALID_END = 4,
    FT_INVALID_CHECKSUM = 5,
    FT_INVALID_LENGTH = 6
};

/**
 * FT frame type
 * @note KNX Spec. 2.1 3/6/2 6.4.3.2 p.23ff
 */
enum FtFrameType
{
    FT_NONE           = 0x00, //!< none / unspecified
    FT_FIXED_START    = 0x10, //!< start byte of a frame with fixed length
    FT_END            = 0x16, //!< end byte of a frame
    FT_VARIABLE_START = 0x68, //!< start byte of a frame with variable length
    FT_ACK            = 0xe5, //!< positive acknowledgment
};

/**
 * FT control field code
 * @note KNX Spec. 3.0 3/6/2 6.4.4 p.25ff
 */
enum FtFunctionCode
{
    FC_SEND_RESET = 0x00,     //!< Reset the remote link
    FC_SEND_UDAT  = 0x03,     //!< User data
    FC_REQ_STATUS = 0x09,     //!< Request status of link
    FC_RESPOND_STATUS = 0x0b, //!< Respond status of link
};

/**
 * Control field
 * @note KNX Spec. 2.1 3/6/2 6.4.4 control field p.25ff
 */
struct FtControlField
{
    bool fromBCUtoDevice;        //!< true if transmission is from BCU to device, false if opposite direction
    bool isRequest;              //!< true if message is from primary (initiating station), otherwise false
    bool frameCountBit;          //!< alternating transmission bit for SEND/CONFIRM transmission
    bool frameCountBitValid;     //!< alternating bit for SEND/CONFIRM
    FtFunctionCode functionCode; //!< ft12 function code e.g. @ref FC_SEND_RESET
};

/**
 * \brief EMI2 Layer access module IDs
 * \note KNX Spec. 3.0 3/6/3 3.1.4 Layer access in EMI2 p.15ff
 */
enum Emi2ModuleID : uint8_t
{
    EMI2_MODULE_DISCARD = 0, ///< Message shall be discarded
    EMI2_MODULE_LL = 1,  ///< Data Link Layer
    EMI2_MODULE_NL = 2,  ///< Network Link Layer
    EMI2_MODULE_TLG = 3, ///< Transport Layer Group oriented
    EMI2_MODULE_TLC = 4, ///< Transport Layer Connection Oriented
    EMI2_MODULE_TLL = 5, ///< Transport Layer local
    EMI2_MODULE_AL = 6,  ///< Application Layer
    EMI2_MODULE_MAN = 7, ///< Management part of the AL
    EMI2_MODULE_PEI = 8, ///< Physical External Interface
    EMI2_MODULE_USR = 9,  ///< Application running in the bus access unit
    EMI2_MODULE_RES = 0xa ///< Reserved?
};

typedef struct
{
    Emi2ModuleID linkLayer;
    Emi2ModuleID networkLayer;
    Emi2ModuleID transportLayerGroupOriented;
    Emi2ModuleID transportLayerConnectionOriented;
    Emi2ModuleID transportLayerLocal;
    Emi2ModuleID applicationLayer;
    Emi2ModuleID managementApplicationLayer;
    Emi2ModuleID physicalExternalInterface;
    Emi2ModuleID user;
    Emi2ModuleID reserved;
} Emi2LayerRedirection;

/**
 * \brief Length of the payload of a PEI_Switch.req: system status and five octets of redirections (octets 2 to 7).
 * \note KNX Spec. 3.0 3/6/3 3.1.4 p.15 Message format
 */
constexpr uint8_t PEI_SWITCH_PAYLOAD_LENGTH = 6;

/**
 * \brief Index of the system status in the payload of a PEI_Switch.req (octet 2 of the message).
 * \note KNX Spec. 3.0 3/6/3 3.1.4 p.15 Message format
 */
constexpr uint8_t PEI_SWITCH_SYSTEM_STATUS_INDEX = 0;

/**
 * \brief System status 00h in a PEI_Switch.req: "do not change memory location system status".
 * \note KNX Spec. 3.0 3/6/3 3.1.4 p.15
 */
constexpr uint8_t PEI_SWITCH_KEEP_SYSTEM_STATUS = 0x00;

/**
 * \brief The system status after a PEI_Switch.req.
 * \details The system status of the request replaces the current one, 00h keeps it. In EMI2 the layers are redirected,
 *          not switched (p.13). A redirection of the Network Layer to the PEI is the Data Link Layer mode, also the
 *          Busmonitor mode: all messages of the Data Link Layer go to the PC, so the transport layer is switched off.
 *          Any other redirection of the Network Layer switches it on. The parity bit follows the transport layer bit
 *          as in BcuBase::loop() for the programming mode.
 * \param payload       The payload of the PEI_Switch.req, starting with the system status (octet 2)
 * \param length        The length of the payload
 * \param systemStatus  The current system status, changed to the new one
 * \return false if the payload is shorter than @ref PEI_SWITCH_PAYLOAD_LENGTH, the system status is not changed then
 * \note KNX Spec. 3.0 3/6/3 3.1.1 p.13, 3.1.4 p.15f Figure 2, 3.3.9.7 p.57
 */
bool peiSwitchSystemStatus(const uint8_t* payload, uint8_t length, uint8_t& systemStatus);

/**
 * \brief The system status after the start of the module, set by BcuFt12::begin().
 * \details EMI: link layer, transport layer, application layer and serial PEI on (1Eh); knxd switches the transport
 *          layer off with its PEI_Switch.req (@ref peiSwitchSystemStatus).
 *          cEMI: the same without the transport layer, with the parity bit (9Ah), so that the bus passes every correct
 *          telegram to the PC. Nothing switches it on again, PID_COMM_MODE keeps the status.
 *          Like most USB and IP interfaces. Deviation from KNX Spec. 3.0 3/6/3 4.1.5.2.4 p.75 Note 1: without Data
 *          Link Layer filtering (PID_FILTERING_MODE_SUPPORT/SELECT, not implemented) only group telegrams with a GA in
 *          the group address table and individual telegrams to the own address would be accepted; the module also
 *          accepts group telegrams without such an entry and individual telegrams to foreign addresses.
 */
#if defined(FT12_CEMI)
constexpr uint8_t INITIAL_SYSTEM_STATUS =
    BCU_STATUS_PARITY | BCU_STATUS_LINK_LAYER | BCU_STATUS_APPLICATION_LAYER | BCU_STATUS_SERIAL_PEI;
#else
constexpr uint8_t INITIAL_SYSTEM_STATUS =
    BCU_STATUS_LINK_LAYER | BCU_STATUS_TRANSPORT_LAYER | BCU_STATUS_APPLICATION_LAYER | BCU_STATUS_SERIAL_PEI;
#endif

/**
 * \brief External message interface codes
 * \details Abbreviations:
 *          - DLL = Data Link Layer
 *          - NL  = Network Link Layer
 *          - TL  = Transport Layer
 *          - TLG = Transport Layer Group oriented
 *          - TLC = Transport Layer Connection Oriented
 *          - TLL = Transport Layer local
 *          - AL  = Application Layer
 *          - ALG = Application Layer Group oriented
 *          - MAN = Application Layer Management part
 *          - PEI = Physical External Interface
 *          - USR = Application running in BCU, if User not running message directed to PEI
 * @note KNX Spec. 3.0 3/6/3 2 Message Format p. 6ff
 */
enum EmiCode
{
    PH_Data_Req_B = 0x01,
    PH_Data_Con_B = 0x1e,
    PH_Data_Ind_B = 0x19,

    // Link layer
    L_Busmon_Ind    = 0x2B,     //!< -> PEI

    L_Data_Req      = 0x11,     //!< -> DLL, Send data to the bus
    L_Data_Con      = 0x2E,     //!< -> NL
    L_Data_Ind      = 0x29,     //!< -> NL, Data from the bus

    L_SystemBroadcast_Req = 0x17,
    L_SystemBroadcast_Con = 0x26,
    L_SystemBroadcast_Ind = 0x28,

    L_Plain_Data_Req = 0x10,    //!< -> DLL

    L_PollData_Req  = 0x13,     //!< -> NL
    L_PollData_Con = 0x25,      //!< -> NL

    L_Meter_Ind = 0x24,

    // Network layer
    N_Data_Individual_Req = 0x21, //!< -> NL
    N_Data_Individual_Con = 0x4e, //!< -> TLC
    N_Data_Individual_Ind = 0x49, //!< -> TLC

    N_Data_Group_Req = 0x22, //!< -> NL
    N_Data_Group_Con = 0x3e, //!< -> TLG
    N_Data_Group_Ind = 0x3a, //!< -> TLG

    N_Data_Broadcast_Req = 0x2c, //!< -> NL
    N_Data_Broadcast_Con = 0x4f, //!< -> TLC
    N_Data_Broadcast_Ind = 0x4d, //!< -> TLC

    N_Data_Poll_Req = 0x23, //!< -> NL
    N_Data_Poll_Con = 0x35, //!< -> TLG

    // Transport layer
    T_Connect_Req = 0x43, //!< -> TLC, Connect request
    T_Connect_Con = 0x86, //!< -> MAN, Connect reply
    T_Connect_Ind = 0x85, //!< -> MAN

    T_Disconnect_Req = 0x44, //!< -> TLC
    T_Disconnect_Con = 0x88, //!< -> MAN
    T_Disconnect_Ind = 0x87, //!< -> MAN

    T_Data_Connected_Req = 0x41, //!< -> TLC, Connected data request
    T_Data_Connected_Con = 0x8e, //!< -> MAN, Connected data reply
    T_Data_Connected_Ind = 0x89, //!< -> MAN

    T_Data_Group_Req = 0x32, //!< -> TLG
    T_Data_Group_Con = 0x7e, //!< -> ALG
    T_Data_Group_Ind = 0x7a, //!< -> ALG

    T_Data_Broadcast_Req = 0x4c, //!< -> TLC
    T_Data_Broadcast_Con = 0x8f, //!< -> MAN
    T_Data_Broadcast_Ind = 0x8d, //!< -> MAN

    T_Data_Individual_Req = 0x4a, //!< -> TLC
    T_Data_Individual_Con = 0x9c, //!< -> MAN
    T_Data_Individual_Ind = 0x94, //!< -> MAN

    T_Poll_Data_Req = 0x33, //!< -> TLG
    T_Poll_Data_Con = 0x75, //!< -> ALG

    M_Connect_Ind = 0xd5, //!< -> User, or PEI if user not running

    M_User_Data_Connected_Req = 0x82, //!< -> MAN
    M_User_Data_Connected_Con = 0xd1, //!< -> User, or PEI if user not running
    M_User_Data_Connected_Ind = 0xd2, //!< -> User, or PEI if user not running

    A_Data_Group_Req = 0x72, //!< -> ALG
    A_Data_Group_Con = 0xee, //!< -> User, or PEI if user not running
    A_Data_Group_Ind = 0xea, //!< -> User, or PEI if user not running

    M_User_Data_Individual_Req = 0x81, //!< -> MAN
    M_User_Data_Individual_Con = 0xde, //!< -> User, or PEI if user not running
    M_User_Data_Individual_Ind = 0xd9, //!< -> User, or PEI if user not running

    A_Poll_Data_Req = 0x73, //!< -> ALG
    A_Poll_Data_Con = 0xe5, //!< -> User, or PEI if user not running

    M_InterfaceObj_Data_Req = 0x9a, //!< -> MAN
    M_InterfaceObj_Data_Con = 0xdc, //!< -> User, or PEI if user not running
    M_InterfaceObj_Data_Ind = 0xd4, //!< -> User, or PEI if user not running

    U_Value_Read_Req = 0x74, //!< -> ALG
    U_Value_Read_Con = 0xe4, //!< -> User
    U_Value_Read_Ind = 0x7c, //!< -> ALG

    U_Flags_Read_Req = 0x7c, //!< -> ALG
    U_Flags_Read_Con = 0xec, //!< -> User

    U_Event_Ind = 0xe7, //!< -> User

    U_Value_Write_Req = 0x71, //!< ->ALG

    U_User_Data_0 = 0xd0, //!< -> User, Spec. says > 0xd0. Does it mean range 0xd0 0xff ?

    PC_Set_Value_Req = 0xa6, //!< -> MAN

    PC_Get_Value_Req = 0xac, //!< -> MAN
    PC_Get_Value_Con = 0xab, //!< -> PEI

    PEI_Identify_Req = 0xa7, //!<         PEI identify request
    PEI_Identify_Con = 0xa8, //!< -> PEI, PEI identify reply
    PEI_Switch_Req = 0xa9,   //!<         Switch the PEI mode

    TM_Timer_Ind = 0xc1, //!< ->User

    // cEMI local device management, KNX Spec. 3.0 3/6/3 4.1.7 p.104ff, Table 1 p.11f
    M_PropRead_Req = 0xfc,  //!< cEMI client -> server, read a property
    M_PropRead_Con = 0xfb,  //!< cEMI server -> client
    M_PropWrite_Req = 0xf6, //!< cEMI client -> server, write a property
    M_PropWrite_Con = 0xf5, //!< cEMI server -> client
    M_Reset_Req = 0xf1,     //!< cEMI client -> server, restart the cEMI server
    M_Reset_Ind = 0xf0,     //!< cEMI server -> client, the cEMI server was restarted
};

/**
 * Converts a @ref FtControlField struct to its corresponding byte representation.
 *
 * @param cf A `FtControlField` structure representing the control field to convert.
 *         - `cf.fromBCUtoDevice`: Sets bit 7 (DIR), representing the physical transmission direction.
 *         - `cf.isRequest`:       Sets bit 6 (PRM), indicating a primary message.
 *         - `cf.frameCountBitValid`: Sets bit 4 (FCV), indicating if the frame count bit is valid.
 *         - `cf.frameCountBit`:  If `frameCountBitValid` is true, sets bit 5 (FCB), the frame count bit.
 *         - `cf.functionCode`:   Sets bits 0-3, representing the function code.
 *
 * @return The resulting byte value.
 */
uint8_t controlFieldToByte(const FtControlField& cf);

/**
 * Converts a byte into a @ref FtControlField
 *
 * @param controlByte - The byte to convert into a @ref FtControlField
 * @return The converted @ref FtControlField
 */
FtControlField controlFieldFromByte(const uint8_t& controlByte);

FtError isValidFixedFrameHeader(const uint8_t* frame, uint8_t frameLength);
FtError isValidVariableFrameHeader(const uint8_t* frame, FtFrameLength frameLength);
uint8_t calcCheckSum(const uint8_t* frame, const uint8_t& userDataLength);

/**
 * \brief Control field of the status response (RESPOND_STATUS) to a REQ_STATUS of the primary station.
 * \details As secondary station the BAU does not set the DFC bit, also while a sent frame waits for its ACK.
 * \return The control field: DIR = 1 (BAU to external station), PRM = 0, RES = 0, DFC = 0, function code
 *         RESPOND_STATUS
 * \note KNX Spec. 3.0 3/6/2 6.4.4.3 p.26 Control field from secondary station
 */
uint8_t statusResponseControlField();

/**
 * \brief Whether a valid received fixed frame is acknowledged with the single character ACK.
 * \details SEND_RESET is a SEND/CONFIRM service, its positive CONFIRM is the single character ACK. REQ_STATUS is a
 *          REQUEST/RESPOND service, its answer is the RESPOND frame (@ref statusResponseControlField) without an ACK.
 *          Other function codes keep the ACK.
 * \param cf Control field of the received fixed frame
 * \return true if the fixed frame is acknowledged with the ACK
 * \note KNX Spec. 3.0 3/6/2 6.4.4.2 p.25 Control field from primary station, 6.4.5.2 p.26 Send/Confirm service,
 *       6.4.5.4 p.27 Request/respond service
 */
bool fixedFrameAcknowledged(const FtControlField& cf);

/**
 * \brief Frame count bit for the next new frame, after a positive acknowledgement (ACK) was received.
 * \details The FCB alternates once for each new SEND/CONFIRM service. A repetition keeps the FCB. The service ends
 *          with the ACK of the waiting frame (here) or at the repeat limit (@ref frameCountBitAfterRepeatLimit). If
 *          the ACK comes after the time-out, the repetition is acknowledged as well; this second ACK, like a late ACK
 *          after the repeat limit, finds no waiting frame and must not alternate the FCB again, otherwise the other
 *          side takes the next new frame for a repetition and drops it.
 * \param frameCountBit      FCB of the last sent frame
 * \param waitingFrameLength Length of the sent frame that waits for this ACK, 0 if no frame waits
 * \return The FCB for the next new frame
 * \note KNX Spec. 3.0 3/6/2 6.4.4.2 p.25 Control field from primary station, 6.4.5.3 p.27 Protection against message
 *       loss or message duplication
 */
bool frameCountBitAfterAck(bool frameCountBit, FtFrameLength waitingFrameLength);

/**
 * \brief Frame count bit for the next new frame, after the service ended at the repeat limit without an ACK.
 * \details The service ends after the maximum number of repetitions, the next frame is a new service and gets the
 *          other FCB. A late ACK of the ended service does not alternate it again (@ref frameCountBitAfterAck).
 * \param frameCountBit FCB of the frame whose service ended
 * \return The FCB for the next new frame
 * \note KNX Spec. 3.0 3/6/2 6.4.4.2 p.25 Control field from primary station, 6.4.5.2 p.26 Send/Confirm service
 */
bool frameCountBitAfterRepeatLimit(bool frameCountBit);

/**
 * \brief Whether a new frame with a valid FCB has to wait before it is sent.
 * \details At most one sent frame waits for its ACK. A new frame waits until the service of the sent frame ends with
 *          its ACK or at the repeat limit; then it is sent as a new service with the FCB of
 *          @ref frameCountBitAfterAck or @ref frameCountBitAfterRepeatLimit.
 * \param waitingFrameLength Length of the sent frame that waits for its ACK, 0 if no frame waits
 * \return true if the new frame has to wait
 * \note KNX Spec. 3.0 3/6/2 6.4.5.1 p.26 General requirements, 6.4.5.2 p.26 Send/Confirm service
 */
bool newFrameWaits(FtFrameLength waitingFrameLength);

/**
 * \brief Whether a received frame is acknowledged now.
 * \details The ACK of a received frame does not wait for the ACK of a sent frame, both directions run at the same
 *          time. Only if a frame already waits for the end of the running service (@ref newFrameWaits), there is no
 *          room for the response to a further new frame; that frame gets no ACK, and the other side repeats it. A
 *          repetition of the last processed frame needs no room: it gets its ACK again and is not processed, so the
 *          other side does not give up while the response waits.
 * \param heldUserDataLength User data length of the frame that waits for the end of the running service, 0 if none
 * \param repetition         true if the received frame is a repetition (@ref Ft12ReceiveState::repeated)
 * \return true if the received frame is acknowledged
 * \note KNX Spec. 3.0 3/6/2 6.4.5.1 p.26 General requirements, 6.4.5.2 p.27 Send/Confirm service (unable to accept),
 *       6.4.5.3 p.27 Protection against message loss or message duplication
 */
bool receivedFrameAccepted(uint8_t heldUserDataLength, bool repetition);

/**
 * \brief Receive state of the secondary station: FCB and checksum of the last processed frame.
 * \details A repetition of the last processed frame gets its ACK again and is not processed a second time. Only a
 *          reset of the remote link forgets the processed frame.
 * \note KNX Spec. 3.0 3/6/2 6.4.5.3 p.27 Protection against message loss or message duplication, 6.4.6 p.27 Reset of
 *       remote link
 */
class Ft12ReceiveState
{
public:
    /**
     * \brief Whether a received frame repeats the last processed frame: same FCB and same checksum.
     * \param frameCountBit FCB of the received frame
     * \param checkSum      Checksum of the received frame
     * \return true if the received frame is a repetition
     */
    [[nodiscard]] bool repeated(bool frameCountBit, uint8_t checkSum) const;

    /**
     * \brief Remember a received frame that is processed now.
     * \param frameCountBit FCB of the processed frame
     * \param checkSum      Checksum of the processed frame
     */
    void processed(bool frameCountBit, uint8_t checkSum);

    /**
     * \brief Reset of the remote link: forget the processed frame, the next FCB is 1.
     */
    void reset();

private:
    bool processedFrameCountBit = true;          //!< FCB of the last processed frame
    int16_t processedCheckSum = InvalidCheckSum; //!< Checksum of the last processed frame, InvalidCheckSum if none
};

/**
 * \brief Bits of one character on the line: start bit, 8 data bits, even parity bit, stop bit.
 * \note KNX Spec. 3.0 3/6/2 6.4.2 p.22 Physical Interface
 */
constexpr uint32_t FT12_CHARACTER_BITS = 11;

/**
 * \brief Time-out for the ACK of a sent frame, started when the frame was written to the serial port.
 * \details The exchange time-out runs from the end of the frame. When serial.write() returns, up to the whole frame
 *          still waits in the transmit buffer. So the time-out adds the transmission time of the whole frame, rounded
 *          up, to the exchange time-out.
 * \param frameLength       Length of the sent frame in octets
 * \param baudRate          Baud rate of the serial port
 * \param exchangeTimeoutMs Exchange time-out in milliseconds, counted from the end of the frame
 * \return The time-out in milliseconds
 * \note KNX Spec. 3.0 3/6/2 6.4.8 p.29 Parameter descriptions (EXCHANGE_TIMEOUT)
 */
uint32_t ackTimeoutMs(FtFrameLength frameLength, uint32_t baudRate, uint32_t exchangeTimeoutMs);

#if defined(FT12_CEMI)
/**
 * \brief Size of the transmit buffer of the serial port in octets in the cEMI mode, for serial.begin() in setup().
 */
constexpr uint16_t FT12_TRANSMIT_BUFFER_SIZE = 128;

/**
 * \brief Octets a RingBuffer of @ref FT12_TRANSMIT_BUFFER_SIZE holds: one less than its size, because a full buffer
 *        would look empty (sblib RingBuffer::full()).
 */
constexpr uint16_t FT12_TRANSMIT_BUFFER_CAPACITY = FT12_TRANSMIT_BUFFER_SIZE - 1;

/**
 * \brief Length of the next part of a frame that is written to the serial port with one serial.write().
 * \details serial.write(data, count) starts the transmitter of an idle serial port only after all count octets are
 *          in the transmit buffer (sblib Serial::write()). If they do not fit, it waits for space that only the
 *          transmit interrupt makes, and no octet goes out until another UART interrupt (a received octet) comes.
 * \param remainingLength Octets of the frame that are not yet written
 * \return Octets to write now, 1 to remainingLength and at most @ref FT12_TRANSMIT_BUFFER_CAPACITY, so that each part
 *         fits into the empty transmit buffer and the first part starts the transmitter
 */
FtFrameLength transmitChunkLength(FtFrameLength remainingLength);

/**
 * \brief Size of the receive buffer of the serial port in octets in the cEMI mode, for serial.begin() in setup().
 * \details A frame of up to 261 octets does not fit into the transmit buffer; while writeFrame() waits, the other side
 *          may send a frame of the same length (@ref octetsReceivedWhileTransmitWaits). 128 octets were too few.
 */
constexpr uint16_t FT12_RECEIVE_BUFFER_SIZE = 256;

/**
 * \brief Octets a RingBuffer of @ref FT12_RECEIVE_BUFFER_SIZE holds, one less than its size (sblib RingBuffer::full()).
 *        The receive interrupt drops each further octet.
 */
constexpr uint16_t FT12_RECEIVE_BUFFER_CAPACITY = FT12_RECEIVE_BUFFER_SIZE - 1;

/**
 * \brief Octets that may arrive at the serial port while loop() waits for the transmit buffer and reads nothing.
 * \details loop() waits in two places:
 *          - writeFrame() waits for room in the transmit buffer (sblib Serial::write(data, count)) until the part of
 *            the frame that does not fit into it has been sent, one octet time per octet;
 *          - sendFt12Ack() waits in serial.flush() until the transmit buffer is empty (sblib Serial::flush()); it
 *            holds at most the rest of a frame and the ACK; if the rest fills the transmit buffer, serial.write()
 *            waits one octet time for room for the ACK first (sblib Serial::write(ch)).
 *          The two waits never follow each other without a read: a frame is written only after the ACK of the
 *          previous one, so the transmit buffer then holds no frame. The other side sends at most one octet per octet
 *          time. Two octets are added: one that was already being received when the wait began and one that waited
 *          unread. The FIFOs of the UART are left out, so the result is an upper limit.
 * \param frameLength Length of the longest frame that is sent, in octets
 * \return The octets that the receive buffer has to take without a loss
 */
constexpr uint16_t octetsReceivedWhileTransmitWaits(const uint16_t frameLength)
{
    constexpr uint16_t ACK_LENGTH = 1;
    constexpr uint16_t OCTETS_BEFORE_THE_WAIT = 2;
    uint16_t writeWaitOctets = 0;
    if (frameLength > FT12_TRANSMIT_BUFFER_CAPACITY)
    {
        writeWaitOctets = frameLength - FT12_TRANSMIT_BUFFER_CAPACITY;
    }
    uint16_t flushWaitOctets = frameLength + ACK_LENGTH;
    if (flushWaitOctets > FT12_TRANSMIT_BUFFER_CAPACITY + ACK_LENGTH)
    {
        // A full transmit buffer and the ACK that waits for room in it
        flushWaitOctets = FT12_TRANSMIT_BUFFER_CAPACITY + ACK_LENGTH;
    }
    if (writeWaitOctets > flushWaitOctets)
    {
        return writeWaitOctets + OCTETS_BEFORE_THE_WAIT;
    }
    return flushWaitOctets + OCTETS_BEFORE_THE_WAIT;
}

/**
 * \brief Whether the receive buffer takes the octets that arrive while loop() reads nothing.
 * \param octets Octets that arrive, e.g. @ref octetsReceivedWhileTransmitWaits
 * \return true if no octet is dropped, also if the buffer is exactly full
 */
constexpr bool receiveBufferTakes(const uint16_t octets)
{
    return octets <= FT12_RECEIVE_BUFFER_CAPACITY;
}
#endif

#endif /* FT12_PROTOCOL_H_ */
/** @}*/
