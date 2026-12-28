/*
 *  spi_2te_board.h - The SPI parts of the 2TE input and LED boards on the host, in place of the sblib SPI
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef SPI_2TE_BOARD_H_
#define SPI_2TE_BOARD_H_

#include <cstdint>

/**
 * @brief The shift register of the input board 2te8x24V_DC_In_4_v02 on SPI0 and the 74HC595 of the LED board
 *        2te8LED_v03 on SPI1, as the host test sees them.
 * @details spi_2te_board.cpp defines the members of the class SPI of the sblib that the application uses, so the
 *          linker takes them instead of sblib/src/spi.cpp. On the host a pin is one word of the emulated GPIO
 *          registers, so the model sees the last level written to a latch pin, not each edge:
 *          - SPI0: the shift register takes the inputs when the latch pin PIO0_2 went low and high again before the
 *            byte is read. The model resets the pin word to a value no write leaves after every byte; a byte read
 *            while the latch is low or without a write to it since the byte before is counted in
 *            readsWithoutLoad() and reads 0 (the register has shifted out its content). A latch pin set to 1 without
 *            the 0 before cannot be told from a pulse.
 *          - SPI1: the 74HC595 takes the shifted byte to its outputs with the rising edge of its latch pin PIO2_4
 *            after the byte. A byte sent while the latch pin is high is counted in ledBytesWhileLatchHigh().
 *          Bit n of a byte is input n or LED n (sensors/binary-inputs/in8-bcu1/src/app_main.cpp, readIO()).
 */
class Spi2teBoard
{
public:
    /** Power-on state: all inputs and LEDs off, no byte transferred. */
    void reset();

    /** Levels at the 8 inputs of the board, bit n = input n. */
    void setInputs(uint8_t levels);
    [[nodiscard]] uint8_t inputs() const;

    /** The LEDs the 74HC595 shows, bit n = LED n. */
    [[nodiscard]] uint8_t leds();

    /** Bytes read on SPI0. */
    [[nodiscard]] uint32_t reads() const;
    /** Bytes read on SPI0 without a latch pulse since the byte before. */
    [[nodiscard]] uint32_t readsWithoutLoad() const;
    /** Bytes sent on SPI1. */
    [[nodiscard]] uint32_t ledBytes() const;
    /** Bytes sent on SPI1 while its latch pin is high. */
    [[nodiscard]] uint32_t ledBytesWhileLatchHigh() const;

    /** Called by SPI::transfer() of the model. */
    uint8_t transfer(bool inputPort, uint8_t sent);

private:
    void takeLedLatch();

    uint8_t inputLevels = 0;
    uint8_t ledShiftRegister = 0;
    uint8_t ledOutputs = 0;
    bool ledLatchPending = false;
    uint32_t inputReads = 0;
    uint32_t inputReadsWithoutLoad = 0;
    uint32_t ledBytesSent = 0;
    uint32_t ledBytesLatchHigh = 0;
};

/** The boards of the device under test. */
extern Spi2teBoard spi2teBoard;

#endif /* SPI_2TE_BOARD_H_ */
