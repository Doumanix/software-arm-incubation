/*
 *  counter_function.h - The function "Counting" of an input: impulses, meter reading and the 1 bit counter.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_COUNTER_FUNCTION_H_
#define IN2_SYSTEMB_COUNTER_FUNCTION_H_

#include "channel_lock.h"
#include "counter_backup.h"
#include "counter_rate.h"
#include "counter_value.h"
#include "input_channel.h"
#include "parameters.h"

#include <sblib/eib/com_objects.h>
#include <sblib/timeout.h>

#include <cstdint>

/**
 * @brief The function "Counting" of one input (main type 4): counts the impulses of the contact.
 * @details The contact counts when it closes, opens or with both changes, each change is one impulse. The impulses
 *          count from the moment the parameters are read, also during the start-up delay; nothing is sent before the
 *          delay is over. The input has an own debounce time that replaces the general one.
 *
 *          The meter reading (object 1) is impulses * multiplier / (impulses per unit * divisor) as the type of the
 *          object, see CounterValue. It is sent every N impulses; in between the object holds the current reading and
 *          can be read. A telegram on the object sets the reading: the impulses become the number that reads as the
 *          value (nothing is sent, counting to N begins again), a value that is not a number or too big for the
 *          calculation is dropped. The object 3 (value 1) sets the count to 0, nothing is sent.
 *
 *          The 1 bit counter sends every N impulses: ON if more impulses than the threshold are counted, else OFF.
 *          With the threshold 1 it sends ON every N impulses ("pulse telegram"). It cannot be set.
 *
 *          A meter reading can have a momentary value (object 2, see CounterRate), which counts the impulses too
 *          and is also sent by the cyclic sending.
 *
 *          Cyclic sending repeats the reading (the state of the 1 bit counter, not the pulse telegram) from the end of
 *          the start-up delay, independent of N. The lock object (value 1: locked) stops sending only: the impulses go
 *          on counting, setting and resetting work, and when the lock ends nothing is sent at once.
 *
 *          The channel stays silent with an unknown code in the octets 3, 33 and 38 and if the number of impulses, the
 *          multiplier, the divisor (not with 1 bit) or N is 0.
 */
class CounterFunction
{
public:
    /**
     * @brief Reads the parameters of @p channel; the count is the one in @p backup, which outlives this function.
     * @param comObjectsInstance  the group objects
     * @param parameters          the loaded parameters
     * @param channel             the channel, from 0
     * @param backup              the counts of all channels
     */
    void configure(ComObjects& comObjectsInstance, const ApplicationParameters& parameters, uint8_t channel,
                   CounterBackup& backup);

    /// The debounce time of the input: the own time of a counting input, else @p generalMs
    [[nodiscard]] uint32_t debounceTime(uint32_t generalMs) const;

    /// The start-up delay is over: the function sends from now on
    void start();

    /// The debounced contact changed; call it also during the start-up delay
    void edge(Edge input);

    /// Runs the cyclic sending, call it in every loop after start()
    void poll();

    /// The bus wrote the object @p channelObject (relative to the first object of the channel)
    void objectUpdated(uint8_t channelObject);

private:
    void count();
    void reset();
    void setReading();
    void sendCyclic();
    void storeState();
    void remember(CounterBackup::Cause cause);
    void send();
    [[nodiscard]] uint32_t stateRaw() const;
    [[nodiscard]] bool bitState() const;
    [[nodiscard]] bool objectFits() const;
    [[nodiscard]] bool canSend() const;

    ComObjects* comObjects = nullptr;
    int firstObject = 0;
    CounterBackup* backup = nullptr;
    uint8_t channelIndex = 0;
    bool ownDebounce = false;  //!< the input counts: it has its own debounce time
    uint32_t debounceMs = 0;   //!< the own debounce time
    bool active = false;       //!< the parameters are valid, the function counts
    bool countClosing = false; //!< closing the contact is an impulse
    bool countOpening = false; //!< opening the contact is an impulse
    bool started = false;      //!< the start-up delay is over
    bool bitCounter = false;   //!< the object is 1 bit: the state of a threshold, or the pulse telegram
    CounterValue value;        //!< the type of the meter reading
    uint32_t pulses = 0;       //!< impulses per unit
    uint32_t multiplier = 0;
    uint32_t divisor = 0;   //!< divisor of the meter reading, with 1 bit the threshold
    uint32_t sendEvery = 0; //!< N: the object is sent every N impulses
    uint32_t sinceSend = 0; //!< impulses since the last time N was reached, kept in the backup
    uint32_t cycleMs = 0;   //!< time of the cyclic sending, 0: not cyclic
    Timeout cycle;
    int64_t impulses = 0; //!< the impulses since the count was reset, kept in the backup
    CounterRate rate;     //!< the momentary value
    ChannelLock lock;
};

#endif /* IN2_SYSTEMB_COUNTER_FUNCTION_H_ */
