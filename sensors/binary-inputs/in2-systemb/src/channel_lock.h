/*
 *  channel_lock.h - The lock object of a channel.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_CHANNEL_LOCK_H_
#define IN2_SYSTEMB_CHANNEL_LOCK_H_

#include <cstdint>

/**
 * @brief The state of the lock object (value 1: locked) of a channel.
 * @details The ETS only enables the object, there is no parameter that switches the lock off.
 */
class ChannelLock
{
public:
    /// Forgets the state: the channel is not locked
    void reset();

    /**
     * @brief The bus wrote the lock object.
     * @param newLocked  the value of the object
     * @return true if the channel is locked or released by this
     */
    [[nodiscard]] bool set(bool newLocked);

    /// true if the channel is locked
    [[nodiscard]] bool locked() const { return isLocked; }

private:
    bool isLocked = false;
};

#endif /* IN2_SYSTEMB_CHANNEL_LOCK_H_ */
