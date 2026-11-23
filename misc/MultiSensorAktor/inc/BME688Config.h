/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef BME688CONFIG_H_
#define BME688CONFIG_H_

#include <stdint.h>

#pragma pack(1)
/**
 * @brief Configuration of a BME688 as ETS writes it (segment 0x6000, ModuleDef "BME688" of the product data).
 *
 * @details ETS writes the 16 bit values with the high byte first; BME688Item::bigEndian() converts them.
 */
struct BME688Config
{
    uint16_t Delay;          //!< seconds between two measurements
    int16_t Offset;          //!< temperature offset in °C, DPT 9 as for the SHT4x
    uint16_t HeaterTemp;     //!< target temperature of the heater in °C
    uint16_t HeaterDuration; //!< time the heater is on before the gas measurement in ms
    uint8_t Address;         //!< I2C address, 0x76 or 0x77
};
#pragma pack()

#endif /* BME688CONFIG_H_ */
