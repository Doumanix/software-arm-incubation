/*
 *  switch_function.h - The function "Switch" of an input: switching, toggling and sending the state.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_SWITCH_FUNCTION_H_
#define IN2_SYSTEMB_SWITCH_FUNCTION_H_

#include "input_channel.h"
#include "parameters.h"

#include <sblib/eib/com_objects.h>
#include <sblib/timeout.h>

#include <cstdint>

/**
 * @brief The function "Switch" of one input, as the ETS has loaded it.
 * @details The function evaluates the octets of the parameter segment, not the selection of the ETS. A channel that is
 *          set to another function, or to a setting this class does not know, stays silent.
 *
 *          Objects of the channel (numbers relative to its first object): 0 switch, toggle or contact state, 1 status
 *          for toggling, 2 additional object, 5 lock object.
 *
 *          Sending the contact state sends a value for the closed and one for the open contact, each can be switched
 *          off. A send delay holds a contact change back; the opposite change within the delay cancels it and sends
 *          nothing. Cyclic sending repeats the state the bus knows, and an edge does not restart the cycle.
 *
 *          The lock object (value 1: locked) stops the function: contact changes are not sent and only change the
 *          remembered state of the contact. Sending the contact state can also send the closed or the open state when
 *          the lock begins; the cycle then repeats that state while the lock lasts, with no such action the state the
 *          bus knew when the lock began, or it stops. A running send delay ends with the lock. When the lock ends
 *          nothing is sent, the state of the contact counts from then on and the next cycle sends it.
 */
class SwitchFunction
{
public:
    /**
     * @brief Reads the parameters of @p channel.
     * @param comObjects  the group objects of the device
     * @param parameters  the loaded parameters
     * @param channel     the channel, from 0
     */
    void configure(ComObjects& comObjects, const ApplicationParameters& parameters, uint8_t channel);

    /**
     * @brief The start-up delay is over.
     * @param readStatus   request the status object of a toggling input from the bus
     * @param contactClosed  the state of the contact; sent if the parameters ask for it after bus power return
     */
    void start(bool readStatus, bool contactClosed);

    /// The debounced input changed
    void edge(Edge input);

    /// Runs the send delay and the cycle, call it in every loop after start()
    void poll();

    /// The bus updated the object @p channelObject of the channel (a number relative to its first object)
    void objectUpdated(uint8_t channelObject);

private:
    enum class Kind : uint8_t
    {
        None,     //!< not this function or a setting that is not known: the channel stays silent
        Switch,   //!< sends a fixed value
        Toggle,   //!< sends the opposite of the state
        SendState //!< sends the state of the contact
    };

    /// What the additional object sends
    enum class Additional : uint8_t
    {
        None,
        SameValue, //!< the value of the object that is switched or toggled
        Inverted,  //!< the opposite of that value
        Fixed      //!< a value of the parameters
    };

    void configureSingleEdge(const ApplicationParameters& parameters, uint8_t channel);
    void configureBothEdges(const ApplicationParameters& parameters, uint8_t channel);
    void configureSendState(const ApplicationParameters& parameters, uint8_t channel, uint8_t subType);
    void configureLock(const ApplicationParameters& parameters, uint8_t channel);
    void setLocked(bool newLocked);
    void edgeState(bool closing);
    void commitState(bool closed);
    void sendState(bool closed);
    void send(bool value);

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    Kind kind = Kind::None;
    bool onClosing = false; //!< the closing contact triggers
    bool onOpening = false; //!< the opening contact triggers
    bool switchValue = false;
    bool toggleState = false;
    Additional additional = Additional::None;
    bool additionalValue = false;

    // Sending the contact state
    bool closedSends = false; //!< a closed contact sends closedValue
    bool closedValue = false;
    bool openSends = false; //!< an open contact sends openValue
    bool openValue = false;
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

    // Lock
    bool lockEnabled = false; //!< the lock object belongs to the function
    bool locked = false;
    bool lockSendsClosed = false; //!< the state "closed" is sent when the lock begins
    bool lockSendsOpen = false;   //!< the state "open" is sent when the lock begins
    bool lockStopsCycle = false;  //!< no cyclic sending while locked
    bool inputClosed = false;     //!< the state of the contact
};

#endif /* IN2_SYSTEMB_SWITCH_FUNCTION_H_ */
