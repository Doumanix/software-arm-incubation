/*
 *  spi_2te_board.cpp - The SPI parts of the 2TE input and LED boards on the host, in place of the sblib SPI
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "spi_2te_board.h"
#include "sblib/digital_pin.h"
#include "sblib/spi.h"

Spi2teBoard spi2teBoard;

namespace
{
    // Latch pins of the boards, sensors/binary-inputs/in8-bcu1/src/app_main.cpp (IN8_24V_2TE): PIO0_2 in
    // setupIO() and scanIO(), PIO2_4 in setupLEDs() and setLEDs()
    constexpr uint32_t INPUT_LATCH_PIN = PIO0_2;
    constexpr uint32_t LED_LATCH_PIN = PIO2_4;

    /** Value of a pin word that digitalWrite() never leaves, it writes 0 or the bit mask of the pin. */
    constexpr uint32_t PIN_NOT_WRITTEN = 0xFFFFFFFF;

    volatile uint32_t& pinWord(const uint32_t pin)
    {
        return gpioPorts[digitalPinToPort(pin)]->MASKED_ACCESS[digitalPinToBitMask(pin)];
    }

    bool pinIsHigh(const uint32_t pin)
    {
        return pinWord(pin) == digitalPinToBitMask(pin);
    }

    bool pinIsLow(const uint32_t pin)
    {
        return pinWord(pin) == 0;
    }

    LPC_SSP_TypeDef* const SSP_PORTS[] = {LPC_SSP0, LPC_SSP1};
} // namespace

void Spi2teBoard::reset()
{
    *this = Spi2teBoard();
}

void Spi2teBoard::setInputs(const uint8_t levels)
{
    inputLevels = levels;
}

uint8_t Spi2teBoard::inputs() const
{
    return inputLevels;
}

uint8_t Spi2teBoard::leds()
{
    takeLedLatch();
    return ledOutputs;
}

uint32_t Spi2teBoard::reads() const
{
    return inputReads;
}

uint32_t Spi2teBoard::readsWithoutLoad() const
{
    return inputReadsWithoutLoad;
}

uint32_t Spi2teBoard::ledBytes() const
{
    return ledBytesSent;
}

uint32_t Spi2teBoard::ledBytesWhileLatchHigh() const
{
    return ledBytesLatchHigh;
}

void Spi2teBoard::takeLedLatch()
{
    if (ledLatchPending && pinIsHigh(LED_LATCH_PIN))
    {
        ledOutputs = ledShiftRegister;
        ledLatchPending = false;
    }
}

uint8_t Spi2teBoard::transfer(const bool inputPort, const uint8_t sent)
{
    // The latch of the LEDs went high after the byte before, if at all, before this transfer
    takeLedLatch();
    if (inputPort)
    {
        inputReads++;
        const bool loaded = pinIsHigh(INPUT_LATCH_PIN);
        pinWord(INPUT_LATCH_PIN) = PIN_NOT_WRITTEN;
        if (!loaded)
        {
            inputReadsWithoutLoad++;
            return 0;
        }
        return inputLevels;
    }

    ledBytesSent++;
    ledShiftRegister = sent;
    ledLatchPending = pinIsLow(LED_LATCH_PIN);
    if (!ledLatchPending)
    {
        ledBytesLatchHigh++;
    }
    return 0;
}

// The members of the class SPI the application uses (sblib/inc/sblib/spi.h)

SPI::SPI(const int spiPort, [[maybe_unused]] const int mode) :
    port(*SSP_PORTS[spiPort])
{}

void SPI::begin() const
{}

void SPI::setClockDivider([[maybe_unused]] const int div) const
{}

void SPI::setDataSize([[maybe_unused]] const SpiDataSize dataSize) const
{}

int SPI::transfer(const int val, [[maybe_unused]] const SpiTransferMode transferMode) const
{
    constexpr uint32_t BYTE_MASK = 0xFF;
    return spi2teBoard.transfer(&port == LPC_SSP0, static_cast<uint8_t>(static_cast<uint32_t>(val) & BYTE_MASK));
}
