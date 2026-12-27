/*
 *  app_main.cpp - The ft12 application's main.
 *
 *  Copyright (c) 2015 Stefan Taferner <stefan.taferner@gmx.at>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <sblib/digital_pin.h>
#include <sblib/io_pin_names.h>
#include <sblib/timeout.h>
#include <sblib/eib/knx_lpdu.h>
#include <sblib/eib/apci.h>
#include <sblib/serial.h>
#include <sblib/bits.h>
#include <sblib/version.h>
#include <cstring>
#include "config.h"
#include "bcu_ft12.h"
#include "ft12_protocol.h"
#include "pending_data_request.h"
#include "debug_handler.h"
#if defined(FT12_CEMI)
#   include "cemi_frame.h"
#   include "indication_queue.h"
#endif


APP_VERSION("SBft12  ", "0", "04")  // Don't forget to also change the build-variable sw_version

auto bcuFt12 = BcuFt12();  //!< Bus coupling unit Mask version 0x0012 of the ft12 module

/** ft12 bit timeout converted in milliseconds */
constexpr uint32_t ft12ExchangeTimeoutMs = 2 * ((FT12_EXCHANGE_TIMEOUT_BITS * 1000/FT12_BAUD_RATE) + 1);
/** ft12 line idle timeout converted in milliseconds */
constexpr uint32_t ft12LineIdleTimeoutMs = 2 * ((FT12_LINE_IDLE_TIMEOUT_BITS * 1000/FT12_BAUD_RATE) + 1);

constexpr uint16_t FT12_MASK_VERSION = 0x0012;

uint8_t ftFrameIn[FT_FRAME_SIZE] = {};        //!< Buffer for incoming FT1.2 frames
FtFrameLength ftFrameInLen = 0;               //!< Length of the data in ftFrameIn
uint8_t ftFrameOut[FT_FRAME_SIZE] = {};       //!< Buffer for preparing FT1.2 frames to send to serial port
uint8_t ftFrameOutBuffer[FT_FRAME_SIZE] = {}; //!< Buffer for outgoing FT1.2 frames which are waiting an ACK
FtFrameLength ftFrameOutBufferLength = 0;     //!< Length of the data in ftFrameOutBuffer

int16_t repeatCounter = 0;                  //! Decrement on every repeat until its zero, initialized with @ref FT12_REPEAT_LIMIT

uint32_t lastSerialRecvTime = 0;
uint32_t lastSerialSendTime = 0;

bool sendFrameCountBit = true;
Ft12ReceiveState ft12ReceiveState; //!< FCB and checksum of the last processed frame, forgotten only in reset()
Timeout ft12AckTimeout;     //!< waiting for ft12 ACK timeout
Timeout knxRxTimeout;       //!< KNX-Rx LED blinking timeout

FtFrameType ftFrameType = FT_NONE;

/** User data length of the frame in ftFrameOut that waits for the end of the running service, 0 if none */
uint8_t ftFrameHeldUserDataLength = 0;

/** A received L_Data.req that waits for the send buffer of the bus, so that loop() never waits for it */
PendingDataRequest pendingDataRequest;

#if defined(FT12_CEMI)
CemiFrame cemiFrame; //!< Converts between cEMI and KNX telegrams, counts discarded telegrams from the bus
IndicationQueue indicationQueue; //!< Telegrams from the bus that wait for the FT1.2 interface
// Every telegram from the bus fits into the empty queue, so none stays in the receive buffer of the bus for good
static_assert(TelegramBufferSize <= IndicationQueue::LONGEST_TELEGRAM_LENGTH);
#endif

#if defined(FT12_CEMI)
/** Size of the transmit buffer of the serial port, see @ref FT12_TRANSMIT_BUFFER_SIZE */
constexpr auto FT12_TRANSMIT_RING_BUFFER_SIZE = RingBuffer::Size::bytes_256;
static_assert(static_cast<uint16_t>(FT12_TRANSMIT_RING_BUFFER_SIZE) == FT12_TRANSMIT_BUFFER_SIZE);

/** Size of the receive buffer of the serial port, see @ref FT12_RECEIVE_BUFFER_SIZE */
constexpr auto FT12_RECEIVE_RING_BUFFER_SIZE = RingBuffer::Size::bytes_256;
static_assert(static_cast<uint16_t>(FT12_RECEIVE_RING_BUFFER_SIZE) == FT12_RECEIVE_BUFFER_SIZE);
// No octet is lost while loop() waits for the transmit buffer
static_assert(receiveBufferTakes(octetsReceivedWhileTransmitWaits(FT_FRAME_SIZE)));

/**
 * \brief Write a frame to the serial port in parts that fit into the transmit buffer.
 * \details A long frame in one serial.write() would not start an idle transmitter (@ref transmitChunkLength); it
 *          waited until the next received octet, so the L_Data.con of a long L_Data.req and the repetitions after the
 *          ACK time-out did not go out.
 * @param frame       The frame to send
 * @param frameLength Length of the frame in octets
 */
void writeFrame(const uint8_t* frame, const FtFrameLength frameLength)
{
    FtFrameLength writtenLength = 0;
    while (writtenLength < frameLength)
    {
        const FtFrameLength chunkLength = transmitChunkLength(frameLength - writtenLength);
        serial.write(&frame[writtenLength], chunkLength);
        writtenLength += chunkLength;
    }
}
#endif

bool ackPending()
{
    // The sent frame waits for its ACK until its service ends with the ACK or at the repeat limit, the same
    // condition as for a held frame. Asking the time-out here would stop it when it just expired
    // (Timeout::expired()), and the frame would never be repeated.
    return newFrameWaits(ftFrameOutBufferLength);
}

void resetTx()
{
    ft12AckTimeout.stop();
    ftFrameOutBufferLength = 0;
    lastSerialSendTime = 0;
    repeatCounter = FT12_REPEAT_LIMIT;
}

void resetRx()
{
    ftFrameInLen = 0;
    ftFrameType = FT_NONE;
    lastSerialRecvTime = 0;
}

/**
 * Reset the buffers.
 */
void reset()
{
#if defined(FT12_CEMI)
    // sendFt12Ack() does not wait: the ACK of a FC_SEND_RESET and the rest of a frame before it still wait in the
    // transmit buffer; clearBuffers() would delete them. The telegrams in the queue are deleted, KNX Spec. 3.0 3/6/2
    // 6.4.6 p.27
    serial.flush();
    indicationQueue.clear();
#endif
    serial.clearBuffers();
    sendFrameCountBit = true;
    ft12ReceiveState.reset();
    resetTx();
    resetRx();
    ftFrameHeldUserDataLength = 0;
    pendingDataRequest.reset();
}

/**
 * \brief Whether the send buffer of the bus can be taken with bcuFt12.acquireSendBuffer() without waiting.
 * \details The sblib offers no query of the buffer state. The sblib and this module take the buffer only in the main
 *          loop and pass it to bus->sendTelegram() at once (TLayer4::sendPreparedTelegram(), the L_Data.req here); the
 *          bus frees it in TLayer4::finishedSendingTelegram() when it ends sending the telegram. So while the bus
 *          sends no frame (Bus::sendingFrame()), the buffer is free. Bus::sendingFrame() also counts a bus
 *          acknowledge, which the receive interrupt starts at the end of a received telegram; so the answer may turn
 *          from true to false while the buffer stays free. A decision on a received frame reads it once and keeps that
 *          answer (PendingDataRequest::received()); a false answer delays the request.
 * \return true if acquireSendBuffer() returns at once
 */
bool sendBufferFree()
{
    return !bcuFt12.bus->sendingFrame();
}

uint8_t * getFtFrameOut()
{
    ///\todo This can't work, because right now there are three ways to land here
    ///      loop()->processVariableFrame->processDataConnectedRequest
    ///      loop()->processVariableFrame
    ///      loop()->processTelegram
    ///      All of them start in loop(), which would reset a pending ACK, but
    ///      calling loop() here would end in a recursion, so DON'T do it.
    //while (ackPending())
    //{
    //    debugFatal();
    //}
    memset(ftFrameOut, 0, sizeof(ftFrameOut)/sizeof(ftFrameOut[0]));
    return ftFrameOut;
}

/**
 * Sends a @ref FT_ACK
 */
void sendFt12Ack()
{
    serial.write(FT_ACK);
    // The cEMI image does not wait in serial.flush(): meanwhile loop() moves the telegrams from the bus into
    // indicationQueue
#if !defined(FT12_CEMI)
    serial.flush(); /// Don't buffer the ACK, send it right now
#endif
    digitalWrite(LED_SERIAL_RX, LED_OFF);
    dump(softUART.println("<-A"));
}

/**
 * Sends a ft12 frame and starts the ack-timeout timer
 * @param frame     ft12 frame to send
 * @param frameSize size of the frame
 */
void sendFt12withAckWaiting(uint8_t* frame, const int32_t frameSize)
{
    constexpr uint8_t CONTROL_FIELD_POSITION = 4;
    if (frameSize < CONTROL_FIELD_POSITION + 1)
    {
        debugFatal();
        return;
    }

    // A new frame never meets a frame that waits for its ACK, sendVariableFrame() holds it back until the service ends
    // and sets the FCB of the new service then. So the FCB is not alternated in the frame only.
    resetTx();

    ftFrameOutBufferLength = frameSize;
    memcpy(ftFrameOutBuffer, frame, ftFrameOutBufferLength);
#if defined(FT12_CEMI)
    writeFrame(frame, ftFrameOutBufferLength);
#else
    serial.write(frame, ftFrameOutBufferLength);
#endif
    lastSerialSendTime = millis();
    // The exchange time-out runs from the end of the frame, KNX Spec. 3.0 3/6/2 6.4.8 p.29
    ft12AckTimeout.start(ackTimeoutMs(ftFrameOutBufferLength, FT12_BAUD_RATE, ft12ExchangeTimeoutMs));
    digitalWrite(LED_SERIAL_RX, LED_ON);
    dump(softUART.print("<-Tx ", ftFrameOutBufferLength);)
}

void sendFt12RepeatedFrame()
{
    if (ftFrameOutBufferLength == 0)
    {
        resetTx();
        return;
    }

    if (repeatCounter <= 0)
    {
        sendFrameCountBit = frameCountBitAfterRepeatLimit(sendFrameCountBit);
        resetTx();
        return;
    }

#if defined(FT12_CEMI)
    writeFrame(ftFrameOutBuffer, ftFrameOutBufferLength);
#else
    serial.write(ftFrameOutBuffer, ftFrameOutBufferLength);
#endif
    ft12AckTimeout.start(ackTimeoutMs(ftFrameOutBufferLength, FT12_BAUD_RATE, ft12ExchangeTimeoutMs));
    repeatCounter--;
    digitalWrite(LED_SERIAL_RX, LED_ON);
    dump(softUART.println("ERROR Tx ", ftFrameOutBufferLength);)
}

/**
 * \brief Send the status response as a fixed frame.
 * 
 * The status response is sent in response to an @ref FC_REQ_STATUS function code. Its data flow control bit is never
 * set, see @ref statusResponseControlField.
 * \note KNX Spec. 3.0 3/6/2 6.4.4.3 p.26 Control Field from secondary station
 * \warning This function is UNTESTED, because I have no idea who would trigger it.
 */
void sendFt12StatusResponse()
{
    dump(softUART.println("FC_RESPOND_STATUS");)
    uint8_t frame[FIXED_FRAME_LENGTH];
    frame[0] = FT_FIXED_START;
    frame[FIXED_FRAME_CONTROL_FIELD_INDEX] = statusResponseControlField();
    frame[2] = frame[1]; // checksum modulo 256 of one byte control field is the same as the control field
    frame[3] = FT_END;
    serial.write(frame, FIXED_FRAME_LENGTH);
}

/**
 * Initialize the application.
 */
BcuBase* setup()
{
    // led init and test
    pinMode(LED_KNX_RX, OUTPUT);    // KNX-Rx LED
    digitalWrite(LED_KNX_RX, LED_ON);
    delay(LED_TEST_MS);
    pinMode(LED_SERIAL_RX, OUTPUT); // Serial-Rx LED
    digitalWrite(LED_SERIAL_RX, LED_ON);
    delay(LED_TEST_MS);
    digitalWrite(LED_KNX_RX, LED_OFF);
    delay(LED_TEST_MS);
    digitalWrite(LED_SERIAL_RX, LED_OFF);

    dump(
        softUART.begin();
        softUART.println("Selfbus ft12");
        softUART.println("-> = Rx (Receive)");
        softUART.println("<- = Tx (Transmit)");
        softUART.println("A  = ACK (EMI)");


        softUART.println("------------------");

    )

    bcuFt12.begin(); // bcu.userRam->status is set in BcuFt12::begin()
    bcuFt12.setOwnAddress(FT_OWN_KNX_ADDRESS);
    serial.setTxPin(PIN_FT_SERIAL_TX);
    pinMode(PIN_FT_SERIAL_RX, SERIAL_RXD | PULL_UP | HYSTERESIS);
#if defined(FT12_CEMI)
    // ACKs are just one byte, and we need to be fast. writeFrame() splits a frame into parts that fit into the transmit
    // buffer
    serial.begin(FT12_BAUD_RATE, SERIAL_8E1, RxTriggerLevel::CHAR_1, FT12_RECEIVE_RING_BUFFER_SIZE,
                 FT12_TRANSMIT_RING_BUFFER_SIZE);
#else
    serial.begin(FT12_BAUD_RATE, SERIAL_8E1, RxTriggerLevel::CHAR_1); /// ACKs are just one byte, and we need to be fast
#endif
    reset();
    return &bcuFt12;
}


/**
 * This is a VERY, VERY dirty hack to replace the KNX sender address 0.0.0 with 15.15.255 for @ref APCI_INDIVIDUAL_ADDRESS_RESPONSE_PDU
 * Older ARM Selfbus devices with clean flash have the default KNX-address 0.0.0 which is not allowed in KNX specification so e.g. knxd ignores their response.
 * Even KNX-address programming with a broadcasted @ref APCI_INDIVIDUAL_ADDRESS_READ_PDU will fail.
 *
 * @warning This is a VERY, VERY dirty hack and not even close to KNX spec!
 *
 * @param frame          The buffer that contains the frame
 * @param funcCode       The function code, e.g. FC_SEND_UDAT
 * @param emi            The @ref EmiCode to send
 * @param userDataLength The length of the frame's payload
 *
 * @return true if sender address was replaced with 15.15.255, otherwise false
 */
bool dirtyCheckAndReplaceInvalidDefaultSenderAddress(uint8_t* frame, const FtFunctionCode& funcCode, const EmiCode& emi, const uint8_t& userDataLength)
{
    // invalid frame example:
    // # 0  1  2  3  4  5  6  7  8  9 10 11 12 13 14 15
    //  68 0A 0A 68 D3 29 B0 00 00 00 00 E1 01 40 CE 16

    // user data indication with length 10?
    if ((emi != L_Data_Ind) || (userDataLength != 0x0A) || ((funcCode & 0x0f) != FC_SEND_UDAT))
    {
        return false;
    }

    // check 0.0.0 for KNX sender and destination address
    if ((frame[7] != 0) || (frame[8] != 0) || (frame[9] != 0) || (frame[10] != 0))
    {
        return false;
    }

    // is apci command = APCI_INDIVIDUAL_ADDRESS_RESPONSE_PDU ??
    if (makeWord(frame[12], frame[13]) != APCI_INDIVIDUAL_ADDRESS_RESPONSE_PDU)
    {
        return false;
    }

    // is response length = 1??
    if ((frame[11] & 0x0f) != 1) // response length in low nibble
    {
        return false;
    }

    // okay seems like we had a bad day
    // -> inject sender address 15.15.255
    frame[7] = 0xff;
    frame[8] = 0xff;
    // Not really an error, more of a warning, but makes it easier to search in log
    dump(softUART.println("ERROR new 0.0.0->15.15.255"))
    return true;
}

/**
 * \brief Send a FT frame of variable length.
 *
 * The frame buffer must have enough space, so that the checksum and end byte are added.
 * @param frame          The buffer that contains the frame
 * @param funcCode       The function code, e.g. FC_SEND_UDAT
 * @param emi            The @ref EmiCode to send
 * @param userDataLength The length of the frame's payload, including the control field and EMI
 */
void sendVariableFrame(uint8_t* frame, const FtFunctionCode& funcCode, const EmiCode& emi, const uint8_t& userDataLength)
{
    if (funcCode != FC_SEND_UDAT)
    {
        // only FC_SEND_UDAT allowed as variable length frame
        debugFatal();
        return;
    }

    if (userDataLength < VARIABLE_FRAME_USER_DATA_LENGTH_MIN)
    {
        debugFatal();
        return;
    }
    if (userDataLength > VARIABLE_FRAME_USER_DATA_LENGTH_MAX)
    {
        debugFatal();
        return;
    }

#if !defined(FT12_CEMI)
    // This is a VERY, VERY dirty hack for older Selfbus devices with default knx address 0.0.0
    dirtyCheckAndReplaceInvalidDefaultSenderAddress(frame, funcCode, emi, userDataLength);
#endif

    // The message code is written before the frame is held, sendHeldFrame() needs it
    frame[MESSAGE_CODE_INDEX] = emi;
    if (newFrameWaits(ftFrameOutBufferLength))
    {
        // The frame (always ftFrameOut) waits there for the end of the running service and gets its control field
        // with the FCB of the new service then, sendHeldFrame()
        ftFrameHeldUserDataLength = userDataLength;
        return;
    }

    const FtControlField cf { true, true, sendFrameCountBit, true, funcCode };
    frame[0] = FT_VARIABLE_START;
    frame[1] = userDataLength;
    frame[2] = userDataLength;
    frame[3] = FT_VARIABLE_START;
    frame[4] = controlFieldToByte(cf);

    frame[4 + userDataLength] = calcCheckSum(frame, userDataLength);
    frame[5 + userDataLength] = FT_END;
    sendFt12withAckWaiting(frame, userDataLength + VARIABLE_FRAME_HEADER_LENGTH);
}

/**
 * \brief Send the frame held back in ftFrameOut, when the service of the previous frame has ended.
 * \note KNX Spec. 3.0 3/6/2 6.4.5.2 p.26 Send/Confirm service, 6.4.5.3 p.27 the FCB alternates for the new service
 */
void sendHeldFrame()
{
    if ((ftFrameHeldUserDataLength == 0) || newFrameWaits(ftFrameOutBufferLength))
    {
        return;
    }
    const uint8_t userDataLength = ftFrameHeldUserDataLength;
    ftFrameHeldUserDataLength = 0;
    const auto emi = static_cast<EmiCode>(ftFrameOut[MESSAGE_CODE_INDEX]);
    sendVariableFrame(ftFrameOut, FC_SEND_UDAT, emi, userDataLength);
}

/**
 * Process a fixed length FT frame
 *
 * @param frame - 4 byte Buffer containing the fixed length frame to process
 * @note KNX Spec. 2.1 3/6/2 6.4.3.2 p.23ff
 */
bool processFixedFrame(const uint8_t* frame)
{
    dump(softUART.print("->Rx ");)
    const FtControlField cf  = controlFieldFromByte(frame[1]);

    if (!cf.isRequest)
    {
        debugFatal();
        return false;
    }

    switch (cf.functionCode)
    {
        case FC_SEND_RESET:
            dump(softUART.println("FC_SEND_RESET");)
            reset();
            return true;

        case FC_REQ_STATUS:
            dump(softUART.println("FC_REQ_STATUS");)
            sendFt12StatusResponse();
            return true;

        default:
            dump(softUART.println("ERROR FC unknown");)
            debugFatal();
            return false;
    }

}

/**
 * Process an L_DataConnected request in frame[]
 */
void handleDataConnectedRequest(const uint8_t * frame, const uint8_t frameLength)
{
    if (frameLength < 14)
    {
        debugFatal();
        return;
    }

    const uint16_t apci = makeWord(frame[12], frame[13]);
    if (apci == APCI_DEVICEDESCRIPTOR_READ_PDU)
    {
        ///\todo Who needs this response to work?
        ///      It's here at least since commit a3dafc9 09.06.2015 12:29:07
        uint8_t * buffer = getFtFrameOut();
        buffer[11] = 0x60 | 3; // routing count in high nibble + response length in low nibble
        buffer[12] = HIGH_BYTE(APCI_DEVICEDESCRIPTOR_RESPONSE_PDU);
        buffer[13] = lowByte(APCI_DEVICEDESCRIPTOR_RESPONSE_PDU);
        buffer[14] = HIGH_BYTE(FT12_MASK_VERSION);
        buffer[15] = lowByte(FT12_MASK_VERSION);
        ///\todo shouldn't userDataLength be 8 (buffer[10..17] (including the control field and EMI) instead of 12?
        sendVariableFrame(buffer, FC_SEND_UDAT, T_Data_Connected_Con, 12);
    }
    else
    {
        dump(softUART.println("ERROR apci unknown 0x", apci);)
        debugFatal();
    }
}

#if defined(FT12_CEMI)
/**
 * Send a cEMI message as FT1.2 variable frame.
 * @param frame      FT1.2 frame, the cEMI message starts at @ref MESSAGE_CODE_INDEX
 * @param cemiLength Length of the cEMI message, 0 sends nothing
 */
void sendCemiFrame(uint8_t* frame, const uint8_t cemiLength)
{
    if (cemiLength == 0)
    {
        return;
    }
    sendVariableFrame(frame, FC_SEND_UDAT, static_cast<EmiCode>(frame[MESSAGE_CODE_INDEX]),
                      cemiLength + CONTROL_FIELD_LENGTH);
}

/**
 * Process an L_Data.req: confirm it and send the telegram to the bus.
 * @note KNX Spec. 3.0 3/6/3 4.1.5.3.3 p.78, 4.1.5.3.4 p.80
 */
void processCemiDataRequest(const uint8_t* cemi, const uint8_t cemiLength)
{
    uint8_t* buffer = getFtFrameOut();
    if (!CemiFrame::isValidRequest(cemi, cemiLength))
    {
        dump(softUART.println("ERROR cEMI req");)
        sendCemiFrame(buffer, CemiFrame::negativeConfirmation(&buffer[MESSAGE_CODE_INDEX], cemi, cemiLength));
        return;
    }

    // Does not wait: the request comes only with a free send buffer (PendingDataRequest, sendStoredDataRequest())
    uint8_t* knxSendBuffer = bcuFt12.acquireSendBuffer();
    const uint16_t knxTelegramLength = CemiFrame::telegramFromRequest(knxSendBuffer, cemi, bcuFt12.ownAddress());
    // As in the EMI mode, the confirmation is sent before the telegram is on the bus
    sendCemiFrame(buffer, CemiFrame::confirmationFromTelegram(&buffer[MESSAGE_CODE_INDEX], knxSendBuffer));
    dump(softUART.println("Kou ", knxTelegramLength);)
    bcuFt12.bus->sendTelegram(knxSendBuffer, knxTelegramLength);
}

/**
 * Process a cEMI message: L_Data.req or local device management.
 * @param cemi       The cEMI message
 * @param cemiLength Length of the cEMI message, at least 1
 */
void processCemiFrame(const uint8_t* cemi, const uint8_t cemiLength)
{
    if (cemi[CEMI_MESSAGE_CODE_INDEX] == L_Data_Req)
    {
        processCemiDataRequest(cemi, cemiLength);
        return;
    }
    uint8_t* buffer = getFtFrameOut();
    sendCemiFrame(buffer, CemiFrame::managementResponse(&buffer[MESSAGE_CODE_INDEX], cemi, cemiLength));
}

/**
 * Process the cEMI message in a FT1.2 variable frame, without the control field.
 * @param frame The FT1.2 frame
 */
void processCemiVariableFrame(const uint8_t* frame)
{
    const uint8_t userDataLength = frame[LENGTH_INDEX];
    if (userDataLength >= VARIABLE_FRAME_USER_DATA_LENGTH_MIN)
    {
        processCemiFrame(&frame[MESSAGE_CODE_INDEX], userDataLength - CONTROL_FIELD_LENGTH);
    }
}
#else
/**
 * \brief Process an EMI L_Data.req: confirm it and send the telegram to the bus.
 * @param emiFrame       The FT1.2 frame of the L_Data.req
 * @param emiFrameLength Length of the frame in octets
 * \note KNX Spec. 3.0 3/6/3 3.3.4.2 p.21
 */
void processEmiDataRequest(const uint8_t* emiFrame, const FtFrameLength emiFrameLength)
{
    const uint8_t userDataLength = emiFrame[1];
    dump(
        /// Include header length, for easier log interpretation
        softUART.print("DataReq ", userDataLength + VARIABLE_FRAME_HEADER_LENGTH);
    )
    const uint8_t emiControl = emiFrame[VARIABLE_FRAME_HEADER_LENGTH];
    // No need to evaluate ack_request(a) (bit 1 of L_Data.req control byte),
    // because L_Data service on KNX TP1 is always acknowledge driven (KNX Spec. 3.0 3/2/2 2.4.2 p.38)
    // but we need to read requested priority to prepare the control byte of the KNX telegram
    const uint8_t emiPriority = emiControl & 0x0c;

    uint8_t * emiSendBuffer = getFtFrameOut();
    memcpy(emiSendBuffer, emiFrame, emiFrameLength - 2);
    // set requested priority and positive ACK flag (last bit 0)
    emiSendBuffer[VARIABLE_FRAME_HEADER_LENGTH] = emiPriority & 0xfe;
    sendVariableFrame(emiSendBuffer, FC_SEND_UDAT, L_Data_Con, userDataLength);

    const uint8_t knxTelegramLength = userDataLength - 2;
    // Does not wait: the request comes only with a free send buffer (PendingDataRequest, sendStoredDataRequest())
    uint8_t * knxSendBuffer = bcuFt12.acquireSendBuffer();

    // copy emiFrame userdata to knxSendBuffer
    memcpy(knxSendBuffer, &emiFrame[VARIABLE_FRAME_HEADER_LENGTH], knxTelegramLength);

    initLpdu(knxSendBuffer, static_cast<KNXPriority>(emiPriority >> 2), false, FRAME_STANDARD);
    dump(softUART.println("Kou ", knxTelegramLength);)
    bcuFt12.bus->sendTelegram(knxSendBuffer, knxTelegramLength);
}
#endif

/**
 * Process a variable length FT frame
 */
bool processVariableFrame(const uint8_t* emiFrame, const FtFrameLength emiFrameLength)
{
    dump(softUART.print("->Rx ");)
    const FtControlField cf  = controlFieldFromByte(emiFrame[4]);

    if (cf.functionCode != FC_SEND_UDAT)
    {
        debugFatal();
        return false;
    }

    const uint8_t checkSum = emiFrame[emiFrameLength - 2];
    if (!cf.frameCountBitValid)
    {
        debugFatal();
        return false;
    }

    if (ft12ReceiveState.repeated(cf.frameCountBit, checkSum))
    {
        // Repetition of the last processed frame, 3/6/2 6.4.5.3: it got its ACK again and is not processed twice
        return true;
    }
    ft12ReceiveState.processed(cf.frameCountBit, checkSum);

#if defined(FT12_CEMI)
    processCemiVariableFrame(emiFrame);
    return true;
#else
    uint8_t * emiSendBuffer;
    auto emiCode = static_cast<EmiCode>(emiFrame[5]);
    switch (emiCode)
    {
    case PEI_Identify_Req: // KNX Spec. 3.0 3/6/3 3.3.9.5 p.56, 57
        /// Build PEI_Identify.con
        dump(softUART.println("Id");)
        emiSendBuffer = getFtFrameOut();
        emiSendBuffer[6]  = HIGH_BYTE(bcuFt12.ownAddress());
        emiSendBuffer[7]  = lowByte(bcuFt12.ownAddress());
        emiSendBuffer[8]  = 0x00; // 6 bytes KNX serial number
        emiSendBuffer[9]  = 0x01;
        emiSendBuffer[10] = 0x00;
        emiSendBuffer[11] = 0x01;
        emiSendBuffer[12] = 0xE4;
        emiSendBuffer[13] = 0x5A; // 6. byte
        emiSendBuffer[14] = 0; ///\todo A byte to much set, which is not transmitted
        sendVariableFrame(emiSendBuffer, FC_SEND_UDAT, PEI_Identify_Con, 10);
        break;

    case PEI_Switch_Req:
        bcuFt12.handlePeiSwitchRequest(&emiFrame[6], emiFrameLength - 8);
        /// Reset has its own EMI code, so don't call reset() here.
        break;

    case T_Connect_Req:
        /// Build T_Connect.con message, KNX Spec 3.0 3/6/3 3.3.6.3 p.34
        dump(softUART.println("Connect");)
        emiSendBuffer = getFtFrameOut();
        emiSendBuffer[6]  = 0; // control (unused)
        emiSendBuffer[7]  = emiFrame[9];  // destination address
        emiSendBuffer[8]  = emiFrame[10]; // destination address
        emiSendBuffer[9]  = 0; // XX
        emiSendBuffer[10] = 0; // 0x00
        emiSendBuffer[11] = 0; ///\todo Again a byte to much set, which is not transmitted
        sendVariableFrame(emiSendBuffer, FC_SEND_UDAT, T_Connect_Con, 7);
        break;

    case T_Data_Connected_Req:
        dump(softUART.println("DataConn ", emiFrameLength);)
        handleDataConnectedRequest(emiFrame, emiFrameLength);
        break;

    case L_Data_Req: // KNX Spec. 3.0 3/6/3 3.3.4.2 p.21
        processEmiDataRequest(emiFrame, emiFrameLength);
        break;

    default:
        dump(softUART.println("ERROR EMI unknown");)
        debugFatal();
        return false;
    }
    return true;
#endif
}

/**
 * \brief Process the stored L_Data.req and release the store, without asking the send buffer again.
 * \details Only after PendingDataRequest::processNow() or DataRequestAction::ProcessStoredThenStore. ftFrameOut takes
 *          its L_Data.con. As in processVariableFrame(), the L_Data.con is sent before the telegram is on the bus.
 */
void processStoredDataRequest()
{
#if defined(FT12_CEMI)
    processCemiVariableFrame(pendingDataRequest.frame());
#else
    processEmiDataRequest(pendingDataRequest.frame(), pendingDataRequest.frameLength());
#endif
    pendingDataRequest.release();
}

/**
 * \brief Process the stored L_Data.req at the end of loop(), as soon as the send buffer of the bus and ftFrameOut are
 *        free and no frame is being received; the ACK of a frame in reception goes first (ProcessStoredThenStore).
 */
void sendStoredDataRequest()
{
    if (pendingDataRequest.processNow(sendBufferFree(), ftFrameHeldUserDataLength, ftFrameType != FT_NONE))
    {
        processStoredDataRequest();
    }
}

/**
 * Send a telegram from the KNX bus as variable frame to the User.
 */
void processTelegram()
{
#if defined(FT12_CEMI)
    uint8_t* buffer = getFtFrameOut();
    uint16_t knxTelegramLength = 0;
    const uint8_t* knxTelegram = indicationQueue.front(knxTelegramLength);
    dump(softUART.print("Kin ", knxTelegramLength);)
    // A telegram that does not fit into a FT1.2 frame is discarded and counted; the next one follows in the next loop()
    const uint8_t cemiLength = cemiFrame.indicationFromTelegram(&buffer[MESSAGE_CODE_INDEX], knxTelegram,
                                                                knxTelegramLength);
    indicationQueue.take();
    if (cemiLength == 0)
    {
        dump(softUART.println(" ERROR discarded ", cemiFrame.discardedTelegrams());)
        return;
    }
    sendCemiFrame(buffer, cemiLength);
    dump(softUART.println();)
#else
    uint8_t * buffer = getFtFrameOut();
    const int32_t knxTelegramLength = bcuFt12.bus->telegramLen - 1; // -1 to exclude the KNX telegram checksum
    dump(softUART.print("Kin ", knxTelegramLength);)

    if (knxTelegramLength < (VARIABLE_FRAME_USER_DATA_LENGTH_MIN - 2)) // -2 exclude control field and EMI
    {
        debugFatal();
        return;
    }
    if (knxTelegramLength > (VARIABLE_FRAME_USER_DATA_LENGTH_MAX - 2)) // -2 exclude control field and EMI
    {
        debugFatal();
        return;
    }
    memcpy(buffer + VARIABLE_FRAME_HEADER_LENGTH, bcuFt12.bus->telegram, knxTelegramLength);
    sendVariableFrame(buffer, FC_SEND_UDAT, L_Data_Ind, knxTelegramLength + 2); // +2 control field and EMI
    dump(softUART.println();)
#endif
}

/**
 * The main processing loop.
 */
void loop()
{
    if (knxRxTimeout.expired())
    {
        digitalWrite(LED_KNX_RX, LED_OFF);
    }

    int32_t rxByte;
    while ((rxByte = serial.read()) > -1) ///\todo read all in once into buffer of size FT_FRAME_SIZE
    {
        lastSerialRecvTime = millis();
        // start byte / frame detection, fixed or variable frame or just an ack
        if (ftFrameType == FT_NONE)
        {
            switch (rxByte)
            {
                case FT_ACK:
                {
                    dump(
                        softUART.println("->A");
                        if (!ackPending())
                        {
                            ///\todo been here with knxd, but it should never happen
                            softUART.println("ERROR FT_NONE:ACK");
                        }
                    )
                    sendFrameCountBit = frameCountBitAfterAck(sendFrameCountBit, ftFrameOutBufferLength);
                    resetTx();
                    sendHeldFrame();
                    digitalWrite(LED_SERIAL_RX, LED_OFF);
                    continue;
                }
                case FT_FIXED_START:
                    ftFrameType = FT_FIXED_START;
                    break;
                case FT_VARIABLE_START:
                    ftFrameType = FT_VARIABLE_START;
                    break;
                case 0xA0: ///\todo Can't find 0xA0 in KNX Spec 3.0 3/6/2 6.4.3 Transmission Frame Format p.22ff
                    dump(softUART.println("ERROR UNKNOWN rxByte 0x", rxByte, HEX);)
                    reset();
                    continue;
                default:
                    /// We may land here on lost bytes, receiving was corrupted, other side closed its serial port...
                    ftFrameType = FT_NONE;
                    continue;
            }
        }

        // buffer overflow prevention
        if (ftFrameInLen >= FT_FRAME_SIZE)
        {
            debugFatal();
            reset();
            continue;
        }

        ftFrameIn[ftFrameInLen++] = rxByte;

        if (rxByte != FT_END)
        {
            continue;
        }

        if (ftFrameType == FT_FIXED_START)
        {
            const FtError ftError = isValidFixedFrameHeader(&ftFrameIn[0], ftFrameInLen);
            switch (ftError)
            {
                case FtError::FT_TOO_SHORT:
                    continue;

                case FtError::FT_TOO_LONG:
                case FtError::FT_INVALID_START:
                case FtError::FT_INVALID_END:
                case FtError::FT_INVALID_CHECKSUM:
                    resetRx();
                    debugFatal();
                    break;

                case FtError::FT_NO_ERROR:
                    if (fixedFrameAcknowledged(controlFieldFromByte(ftFrameIn[FIXED_FRAME_CONTROL_FIELD_INDEX])))
                    {
                        sendFt12Ack();
                    }
                    dump(
                        if (ackPending())
                        {
                            /// This may happen, both directions run at the same time (3/6/2 6.4.5.1)
                            softUART.println("ERROR FT_FIXED_START: ACK pending");
                        }
                    );

                    if (!processFixedFrame(&ftFrameIn[0]))
                    {
                        debugFatal();
                    }
                    resetRx();
                    break;

                default:
                    debugFatal();
                    resetRx();
                    break;
            }
        }
        else if (ftFrameType == FT_VARIABLE_START)
        {
            const FtError ftError = isValidVariableFrameHeader(&ftFrameIn[0], ftFrameInLen);
            switch (ftError)
            {
                case FtError::FT_TOO_SHORT:
                    continue;

                case FtError::FT_TOO_LONG:
                case FtError::FT_INVALID_START:
                case FtError::FT_INVALID_END:
                case FtError::FT_INVALID_CHECKSUM:
                case FtError::FT_INVALID_LENGTH:
                    resetRx();
                    dump(softUART.print("ERROR invalid frame ");)
                    break;

                case FtError::FT_NO_ERROR:
                {
                    // A repetition gets its ACK again and is dropped in processVariableFrame()
                    const FtControlField receivedCf = controlFieldFromByte(ftFrameIn[CONTROL_FIELD_INDEX]);
                    const uint8_t receivedCheckSum = ftFrameIn[ftFrameInLen - CHECK_SUM_OFFSET_FROM_END];
                    const bool repetition = ft12ReceiveState.repeated(receivedCf.frameCountBit, receivedCheckSum);
                    if (!receivedFrameAccepted(ftFrameHeldUserDataLength, repetition))
                    {
                        // No room for a further response; without the ACK the other side repeats the frame
                        resetRx();
                        break;
                    }
                    // A L_Data.req never waits here for the send buffer of the bus; its state is read once
                    const DataRequestAction action = pendingDataRequest.received(ftFrameIn, ftFrameInLen, repetition,
                                                                                 sendBufferFree(),
                                                                                 ftFrameHeldUserDataLength);
                    if (action == DataRequestAction::Reject)
                    {
                        // A L_Data.req is already stored; without the ACK the other side repeats the frame
                        resetRx();
                        break;
                    }
                    sendFt12Ack();
                    if (action == DataRequestAction::ProcessStoredThenStore)
                    {
                        // The ACK went first; the stored request goes now with the decision above, not asked again
                        processStoredDataRequest();
                    }
                    if ((action == DataRequestAction::Store) || (action == DataRequestAction::ProcessStoredThenStore))
                    {
                        // After both actions the store takes the frame (PendingDataRequest, host test)
                        if (!pendingDataRequest.store(ftFrameIn, ftFrameInLen))
                        {
                            debugFatal();
                        }
                        // sendStoredDataRequest() processes it; a repetition is recognised and dropped
                        ft12ReceiveState.processed(receivedCf.frameCountBit, receivedCheckSum);
                        resetRx();
                        break;
                    }
                }
                    dump(
                        if (ackPending())
                        {
                            /// This may happen, both directions run at the same time (3/6/2 6.4.5.1)
                            softUART.println("ERROR FT_VARIABLE_START: ACK pending");
                        }
                    );
                    if (!processVariableFrame(&ftFrameIn[0], ftFrameInLen))
                    {
                        debugFatal();
                    }
                    resetRx();
                    break;

                default:
                    debugFatal();
                    resetRx();
                    break;
            }
        }
    }

    if (ft12AckTimeout.expired())
    {
        sendFt12RepeatedFrame();
        // The service may have ended at the repeat limit
        sendHeldFrame();
    }

    sendStoredDataRequest();

#if defined(FT12_CEMI)
    // Also while a sent frame waits for its ACK, so that the receive buffer of the bus is free for the next telegram.
    // If the queue is full, the telegram stays there and the bus drops further ones without an acknowledge (sblib
    // Bus), as without the queue
    if (bcuFt12.bus->telegramReceived() &&
        indicationQueue.put(bcuFt12.bus->telegram,
                            static_cast<uint16_t>(bcuFt12.bus->telegramLen - LPDU_CHECKSUM_LENGTH)))
    {
        digitalWrite(LED_KNX_RX, LED_ON);
        knxRxTimeout.start(LED_KNX_RX_BLINK_TIME_MS);
        bcuFt12.bus->discardReceivedTelegram();
    }
    // The oldest telegram goes when no frame waits for its ACK; a held frame waits only then (sendVariableFrame())
    if (!indicationQueue.empty() && !ackPending())
    {
        processTelegram();
    }
#else
    if (bcuFt12.bus->telegramReceived() && !ackPending())
    {
        digitalWrite(LED_KNX_RX, LED_ON);
        knxRxTimeout.start(LED_KNX_RX_BLINK_TIME_MS);
        if (ftFrameOutBufferLength == 0)
        {
            processTelegram();
            bcuFt12.bus->discardReceivedTelegram();
        }
    }
#endif

    if (ftFrameType != FT_NONE && elapsed(lastSerialRecvTime) > ft12ExchangeTimeoutMs)
    {
        resetRx();
    }
}

/**
 * The processing loop while no KNX-application is loaded
 */
void loop_noapp()
{
    loop();
}
