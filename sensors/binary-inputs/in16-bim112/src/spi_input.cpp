/**
 * spi_input.cpp - Inputs of the 2TE board read by SPI (variant SPI_IO_2TE)
 *
 * Pins, SPI settings and the order of the latch edges as in sensors/binary-inputs/in8-bcu1/src/app_main.cpp
 * (IN8_24V_2TE).
 *
 * @par
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 */

#if defined(SPI_IO_2TE)

#   include "spi_input.h"

namespace
{
    constexpr uint32_t INPUT_CLOCK_PIN = PIO0_6; //!< SCK0, IO1 of the 2TE controller
    constexpr uint32_t INPUT_DATA_PIN = PIO0_8;  //!< MISO0, IO2 of the 2TE controller
    constexpr uint32_t INPUT_LATCH_PIN = PIO0_2; //!< parallel load of the shift register, IO3 of the 2TE controller
    constexpr uint32_t LED_CLOCK_PIN = PIO2_1;   //!< SCK1
    constexpr uint32_t LED_DATA_PIN = PIO2_3;    //!< MOSI1
    constexpr uint32_t LED_LATCH_PIN = PIO2_4;   //!< storage register clock of the 74HC595

    constexpr int SPI_CLOCK_DIVIDER = 128;
    constexpr int READ_FILL_BYTE = 0x00; //!< sent while the inputs are read, MOSI0 is not connected
} // namespace

SpiInput::SpiInput() :
    inputSpi(SPI_PORT_0),
    ledSpi(SPI_PORT_1)
{}

void SpiInput::begin(const int noOfChannels, const int baseAddress)
{
    pinMode(INPUT_DATA_PIN, OUTPUT | SPI_MISO);
    pinMode(INPUT_LATCH_PIN, OUTPUT);
    pinMode(INPUT_CLOCK_PIN, OUTPUT | SPI_CLOCK);
    inputSpi.setClockDivider(SPI_CLOCK_DIVIDER);
    inputSpi.begin();
    inputSpi.setDataSize(SPI_DATA_8BIT);

    pinMode(LED_CLOCK_PIN, OUTPUT | SPI_CLOCK);
    pinMode(LED_DATA_PIN, OUTPUT | SPI_MOSI);
    pinMode(LED_LATCH_PIN, OUTPUT);
    ledSpi.setClockDivider(SPI_CLOCK_DIVIDER);
    ledSpi.begin();
    ledSpi.setDataSize(SPI_DATA_8BIT);

    // The SPI ports are ready, Input::begin() reads the inputs with scan()
    Input::begin(noOfChannels, baseAddress);
}

void SpiInput::scan()
{
    // The shift register takes the inputs while the latch is low and shifts them out after it went high
    digitalWrite(INPUT_LATCH_PIN, false);
    digitalWrite(INPUT_LATCH_PIN, true);
    inputState = static_cast<unsigned int>(inputSpi.transfer(READ_FILL_BYTE));

    // The 74HC595 shows the shifted byte with the rising edge of its latch
    digitalWrite(LED_LATCH_PIN, false);
    ledSpi.transfer(static_cast<int>(inputState));
    digitalWrite(LED_LATCH_PIN, true);
}

#endif /* SPI_IO_2TE */
