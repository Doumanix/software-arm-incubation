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
 * @details A channel whose parameters say "no lock" ignores the object and is never locked.
 */
class ChannelLock
{
public:
    /// Reads the octet of the parameter "behaviour on lock"; forgets the state
    void configure(uint8_t lockOctet);

    /**
     * @brief The bus wrote the lock object.
     * @param newLocked  the value of the object
     * @return true if the channel is locked or released by this
     */
    [[nodiscard]] bool set(bool newLocked);

    /// true if the channel is locked
    [[nodiscard]] bool locked() const { return isLocked; }

private:
    bool enabled = false; //!< the lock object belongs to the function
    bool isLocked = false;
};

#endif /* IN2_SYSTEMB_CHANNEL_LOCK_H_ */
