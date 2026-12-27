/*
 *  in4_device.h - The in4-bcu2 application on the host: input pins in, group telegrams out
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef IN4_DEVICE_H_
#define IN4_DEVICE_H_

#include "scenario_device.h"
#include <cstdint>
#include <vector>

/** @brief Restores the emulated power-on state and the global BCU of the application before each case. */
struct In4TestFixture : HostTestFixture
{
    In4TestFixture();
};

/** Object x.1 of input n (COMOBJ_PRIMARY1 + n - 1, com_objs.h). */
[[nodiscard]] uint32_t primaryObject(uint32_t input);

/** Group address of object k in the image of In4Device. */
[[nodiscard]] uint16_t objectAddress(uint32_t object);

/**
 * @brief The in4-bcu2 application with a BCU2 user EEPROM image built for the test.
 * @details The image holds the tables as the sblib BCU2 reads them (UserEepromBCU2, ComObjectsBCU2) with one 1 bit
 *          object and one group address for every object number the application uses (primary, secondary and
 *          lock object of each input). The parameters of each input are those of a switch: rising edge ON and
 *          falling edge OFF on the primary object, no command on the secondary object. The channel type of each
 *          input (enum ChannelType, com_objs.h) is the only parameter a scenario chooses.
 */
class In4Device : public ScenarioDevice
{
public:
    /** @param types - channel type of input 1 to 4 */
    explicit In4Device(const std::vector<uint8_t>& types);

    /** Input n changes and stays until the debounce time has passed. */
    void setInput(uint32_t input, bool value);
    /** Number of group write telegrams sent on the objects of input n (primary, secondary, lock). */
    [[nodiscard]] size_t sentCountOfInput(uint32_t input) const;

private:
    In4TestFixture fixture;
};

#endif /* IN4_DEVICE_H_ */
