/*
 *  contact_state_sequence.h - Sending the state of a contact: send delay, cycle, bus power return and lock.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_CONTACT_STATE_SEQUENCE_H_
#define IN2_SYSTEMB_CONTACT_STATE_SEQUENCE_H_

#include "parameters.h"

#include <sblib/timeout.h>

#include <cstdint>

/**
 * @brief Whoever sends a contact state: the function that owns a ContactStateSequence.
 */
class ContactStateSender
{
public:
    /// The sequence decided to send the state of the contact: closed or open
    virtual void sendContactState(bool closed) = 0;

protected:
    ~ContactStateSender() = default;
};

/**
 * @brief When the state of a contact is sent: the part of "send the contact state" that does not depend on the value.
 * @details A send delay holds a contact change back; the opposite change within the delay cancels it and sends
 *          nothing. Cyclic sending repeats the state the bus knows, and an edge does not restart the cycle. After bus
 *          power return the state is sent if the parameters say so.
 *
 *          The lock stops the sending: contact changes only change the remembered state of the contact. Some settings
 *          send the closed or the open state when the lock begins; the cycle then repeats that state while the lock
 *          lasts, with no such action the state the bus knew when the lock began, or it stops. A running send delay
 *          ends with the lock. When the lock ends nothing is sent, the state of the contact counts from then on and
 *          the next cycle sends it.
 */
class ContactStateSequence
{
public:
    /**
     * @brief Reads the parameters of @p channel.
     * @param parameters      the loaded parameters
     * @param channel         the channel, from 0
     * @param subType         the setting of the channel: not delayed or delayed for closing, opening or both
     * @param readLockAction  the octet at the offset of the lock is the action when the lock begins; if not, there is
     *                        no action
     * @param contactSender   gets the contact states that are sent
     * @return false if @p subType is not a setting that sends the contact state
     */
    [[nodiscard]] bool configure(const ApplicationParameters& parameters, uint8_t channel, uint8_t subType,
                                 bool readLockAction, ContactStateSender& contactSender);

    /// Stops the delay and the cycle
    void stop();

    /**
     * @brief The start-up delay is over: sends the state if the parameters ask for it after bus power return.
     * @param contactClosed  the state of the contact
     */
    void start(bool contactClosed);

    /// The contact changed and the channel is not locked
    void edge(bool closing);

    /// Runs the send delay and the cycle, call it in every loop after start()
    void poll();

    /// The channel is locked
    void lockBegins();

    /// The channel is released
    void lockEnds(bool contactClosed);

private:
    void commit(bool closed);
    void sendState(bool closed);

    ContactStateSender* sender = nullptr;
    bool delayClosed = false; //!< sending the closed state is delayed
    bool delayOpen = false;   //!< sending the open state is delayed
    uint32_t delayMs = 0;
    bool sendClosedAtStart = false; //!< the closed state is sent after the start
    bool sendOpenAtStart = false;   //!< the open state is sent after the start
    uint32_t cycleMs = 0;           //!< 0: not cyclic
    bool busClosed = false;         //!< the state the bus knows
    bool pendingClosed = false;     //!< the state that waits for the send delay
    Timeout delay;
    Timeout cycle;
    bool lockSendsClosed = false; //!< the state "closed" is sent when the lock begins
    bool lockSendsOpen = false;   //!< the state "open" is sent when the lock begins
    bool lockStopsCycle = false;  //!< no cyclic sending while locked
};

#endif /* IN2_SYSTEMB_CONTACT_STATE_SEQUENCE_H_ */
