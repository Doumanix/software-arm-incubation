/*
 *  counter_function.h - The function "Counting" of an input: impulses and the one bit counter.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_COUNTER_FUNCTION_H_
#define IN2_SYSTEMB_COUNTER_FUNCTION_H_

#include "channel_lock.h"
#include "input_channel.h"
#include "parameters.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief The function "Counting" of one input (main type 4): counts the impulses of the contact.
 * @details The contact counts when it closes, opens or with both changes, each change is one impulse. The impulses
 *          count from the moment the parameters are read, also during the start-up delay; nothing is sent before the
 *          delay is over. The input has an own debounce time that replaces the general one.
 *
 *          The one bit counter sends every N impulses: ON if more impulses than the threshold are counted, else OFF.
 *          With the threshold 1 it sends ON every N impulses ("pulse telegram"). The object 2 (value 1) sets the
 *          count to 0, nothing is sent. The lock object (value 1: locked) stops sending only: the impulses go on
 *          counting, setting and resetting work, and when the lock ends nothing is sent at once.
 *
 *          The channel stays silent with an unknown code in the octets 3, 33 and 38 and if the number of impulses, the
 *          multiplier or N is 0.
 */
class CounterFunction
{
public:
    /**
     * @brief Reads the parameters of @p channel and forgets the count.
     * @param comObjectsInstance  the group objects
     * @param parameters          the loaded parameters
     * @param channel             the channel, from 0
     */
    void configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters, uint8_t channel);

    /// The debounce time of the input: the own time of a counting input, else @p generalMs
    [[nodiscard]] uint32_t debounceTime(uint32_t generalMs) const;

    /// The start-up delay is over: the function sends from now on
    void start();

    /// The debounced contact changed; call it also during the start-up delay
    void edge(Edge input);

    /// The bus wrote the object @p channelObject (relative to the first object of the channel)
    void objectUpdated(uint8_t channelObject);

private:
    void count();
    void reset();
    void storeState();
    void send();
    [[nodiscard]] bool bitState() const;
    [[nodiscard]] bool canSend() const;

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    bool ownDebounce = false;  //!< the input counts: it has its own debounce time
    uint32_t debounceMs = 0;   //!< the own debounce time
    bool active = false;       //!< the parameters are valid, the function counts
    bool countClosing = false; //!< closing the contact is an impulse
    bool countOpening = false; //!< opening the contact is an impulse
    bool started = false;      //!< the start-up delay is over
    uint32_t sendEvery = 0;    //!< N: the object is sent every N impulses
    uint32_t sinceSend = 0;    //!< impulses since the last time N was reached
    uint32_t threshold = 0;    //!< the one bit counter is ON with more impulses than this
    int64_t impulses = 0;      //!< the impulses since the parameters were read or the count was reset
    ChannelLock lock;
};

#endif /* IN2_SYSTEMB_COUNTER_FUNCTION_H_ */
