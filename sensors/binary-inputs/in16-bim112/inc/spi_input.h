/**
 * spi_input.h - Inputs of the 2TE board read by SPI (variant SPI_IO_2TE)
 *
 * @par
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 */

#ifndef IN16_BIM112_SPI_INPUT_H_
#define IN16_BIM112_SPI_INPUT_H_

#include "input.h"
#include "sblib/spi.h"

/**
 * @brief The 8 inputs of the board 2te8x24V_DC_In_4_v02, read from its shift register by SPI0, and the LEDs of the
 *        board 2te8LED_v03, which show them through the 74HC595 on SPI1.
 * @details Works with the 2TE controller from v1.04 on, as in8-bcu1 (IN8_24V_2TE). Bit n of the shift register is
 *          channel n, not inverted. Debouncing and the parameters are those of @ref Input.
 */
class SpiInput : public Input
{
public:
    SpiInput();

    /**
     * @brief Configures SPI0 for the inputs and SPI1 for the LEDs, then as @ref Input::begin().
     *
     * @param noOfChannels - number of channels, 8
     * @param baseAddress  - address of the debounce time in the user EEPROM
     */
    void begin(int noOfChannels, int baseAddress);

    /**
     * @brief Loads the inputs into the shift register, reads them and shows them on the LEDs.
     */
    void scan() override;

private:
    SPI inputSpi; //!< SPI0, shift register of the inputs
    SPI ledSpi;   //!< SPI1, 74HC595 of the LEDs
};

#endif /* IN16_BIM112_SPI_INPUT_H_ */
