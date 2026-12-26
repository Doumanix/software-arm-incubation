/*
 *  pending_data_request.h - A received L_Data.req that waits for the send buffer of the bus
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef PENDING_DATA_REQUEST_H_
#define PENDING_DATA_REQUEST_H_

#include "ft12_protocol.h"
#include <cstdint>

/**
 * \brief What happens with a valid received variable frame.
 * \details After Store and ProcessStoredThenStore @ref PendingDataRequest::store always takes the frame (for
 *          ProcessStoredThenStore after the stored request was processed and released).
 */
enum class DataRequestAction : uint8_t
{
    Accept,                 //!< ACK and process the frame now, as before (a repetition is dropped after its ACK)
    Store,                  //!< ACK and store the L_Data.req, it is processed when the send buffer of the bus is free
    ProcessStoredThenStore, //!< ACK, then process the stored L_Data.req without asking again, then store this one
    Reject,                 //!< No ACK, the other side repeats the frame
};

/**
 * \brief One received L_Data.req that waits for the send buffer of the bus.
 * \details Processing a L_Data.req takes the send buffer of the bus, which is free only after the previous telegram
 *          is on the bus. Waiting for it in loop() stops reading the serial port; the ACK of the next frame is late and
 *          the other side repeats it. Instead the L_Data.req is acknowledged and stored here; loop() processes it as
 *          soon as the send buffer is free and no frame is being received. While one waits here and cannot go yet, a
 *          further new L_Data.req gets no ACK, so that the requests are processed in the order of their reception.
 *          Other frames (PEI services) do not need the send buffer and are accepted as before.
 * \note KNX Spec. 3.0 3/6/2 6.4.5.2 p.27 Send/Confirm service (unable to accept), 6.4.6 p.27 Protocol
 *       Initialisation
 */
class PendingDataRequest
{
public:
    /**
     * \brief Decide on a valid received variable frame.
     * \details A new L_Data.req is stored (@ref store) if the send buffer is busy. If the stored request can be
     *          processed now (@ref processNow), the ACK of the new frame goes first, then the stored request is
     *          processed with the same answer of sendBufferFree and takes the send buffer, then the new one is stored.
     *          So the ACK does not wait behind the L_Data.con of the stored request (EXCHANGE_TIMEOUT, 3/6/2 6.4.8
     *          p.29), and the store is free for the new one. Only SEND_UDAT with a valid FCB is stored, as
     *          processVariableFrame() processes only such a frame; any other frame is accepted as before.
     * \param frame              The received FT1.2 variable frame, from the start octet to the end octet
     * \param frameLength        Length of the frame in octets
     * \param repetition         true if the frame repeats the last processed or stored frame
     * \param sendBufferFree     true if the send buffer of the bus can be taken without waiting, read once per frame
     * \param heldUserDataLength User data length of the frame that waits in the transmit frame buffer for the end of
     *                           the running service, 0 if none
     * \return What happens with the frame
     */
    [[nodiscard]] DataRequestAction received(const uint8_t* frame, FtFrameLength frameLength, bool repetition,
                                             bool sendBufferFree, uint8_t heldUserDataLength) const;

    /**
     * \brief Store a L_Data.req for which @ref received returned Store or ProcessStoredThenStore.
     * \param frame       The received FT1.2 variable frame
     * \param frameLength Length of the frame in octets, at most FT_FRAME_SIZE
     * \return true if the frame is stored, false if the store is still full or the frame too long
     */
    bool store(const uint8_t* frame, FtFrameLength frameLength);

    /**
     * \brief Whether the stored L_Data.req is processed now, outside of the decision on a received frame.
     * \param sendBufferFree     true if the send buffer of the bus can be taken without waiting
     * \param heldUserDataLength User data length of the frame that waits in the transmit frame buffer for the end of
     *                           the running service, 0 if none; the L_Data.con of the stored request needs that buffer
     * \param frameInReception   true while a frame is being received; its ACK must not wait behind the L_Data.con of
     *                           the stored request, which then goes after that ACK (ProcessStoredThenStore)
     * \return true if a L_Data.req is stored and can be processed now
     */
    [[nodiscard]] bool processNow(bool sendBufferFree, uint8_t heldUserDataLength, bool frameInReception) const;

    /**
     * \brief The stored FT1.2 frame, valid until @ref release or @ref reset.
     */
    [[nodiscard]] const uint8_t* frame() const;

    /**
     * \brief Length of the stored FT1.2 frame in octets, 0 if none is stored.
     */
    [[nodiscard]] FtFrameLength frameLength() const;

    /**
     * \brief The stored L_Data.req was processed, the store is free for the next one.
     */
    void release();

    /**
     * \brief Reset of the remote link: the secondary station deletes the messages in its buffer.
     * \note KNX Spec. 3.0 3/6/2 6.4.6 p.27 Protocol Initialisation
     */
    void reset();

private:
    uint8_t storedFrame[FT_FRAME_SIZE] = {}; //!< The stored FT1.2 frame
    FtFrameLength storedFrameLength = 0; //!< Length of the stored frame, 0 if the store is free
};

#endif /* PENDING_DATA_REQUEST_H_ */
