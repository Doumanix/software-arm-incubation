/*
 *  bus_return.h - Bus voltage return with BUSFAIL: the ADC interrupt reports it, the main loop starts the application
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef INC_BUS_RETURN_H_
#define INC_BUS_RETURN_H_

#ifdef BUSFAIL
#   include <stdint.h>
#   include <sblib/always_inline.h>
#   include <sblib/interrupt.h>

#   ifndef IAP_EMULATION
/**
 * @brief Masks all interrupts for a short section shared with the ADC interrupt.
 * @return PRIMASK of the caller, for @ref busReturnUnlock
 */
ALWAYS_INLINE uint32_t busReturnLock()
{
    const uint32_t primask = __get_PRIMASK();
    noInterrupts();
    return primask;
}

/**
 * @brief Ends a section of @ref busReturnLock with the PRIMASK of its caller.
 * @param primask - the value busReturnLock() returned
 */
ALWAYS_INLINE void busReturnUnlock(const uint32_t primask)
{
    __set_PRIMASK(primask);
}
#   else
// The host tests model the interrupt mask: an ADC interrupt held back by it comes in at busReturnUnlock()
uint32_t busReturnLock();
void busReturnUnlock(uint32_t primask);
#   endif

#endif /* BUSFAIL */

#endif /* INC_BUS_RETURN_H_ */
