/*
 *  channel.h - Base class for the different channel operations
 *
 *  Copyright (c) 2015 Martin Glueck <martin@mangari.org>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef CHANNEL_H_
#define CHANNEL_H_

#include <sblib/types.h>
#include <sblib/timeout.h>
#include "debug.h"
/*
 * Base class which defines the interface used by the different channel
 * types for the real implementation.
 *
 * Common code also resides in this class.
 */
class Channel
{
public:
    Channel(unsigned int no, unsigned int longPress) :
            locked(0), grouped(false), longPressTime(longPress), number(no)
    {
    }
    ;
    virtual void inputChanged(int value);
    virtual void lockedInputChanged(int value); // the input changed while the channel is locked, nothing is sent
    virtual void checkPeriodic(void);
    virtual void setLock(unsigned int value);
    virtual void objectChanged(int value);		//for LED output function only
    virtual void resetObjectUpdated(unsigned int value); // the bus wrote channel object 0 (counter reset)
    bool isLocked();
    bool isGrouped();

protected:
    bool locked;
    bool grouped; //!< the channel is part of a grouped pair, both use the objects of the first channel
    unsigned int longPressTime;
    unsigned int number;
    Timeout timeout;
};

inline bool Channel::isLocked(void)
{
    return locked;
}

inline bool Channel::isGrouped(void)
{
    return grouped;
}
#endif /* CHANNEL_H_ */
