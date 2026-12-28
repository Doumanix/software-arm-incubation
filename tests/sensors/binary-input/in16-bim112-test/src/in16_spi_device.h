/*
 *  in16_spi_device.h - Test steps for the in16 variant BI8_2TE_SPI (SPI_IO_2TE) on the 2TE boards
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef IN16_SPI_DEVICE_H_
#define IN16_SPI_DEVICE_H_

#include "in16.h"
#include "eeprom_image.h"
#include "scenario_device.h"
#include <cstddef>
#include <cstdint>
#include <vector>

/** Channels of the application M-0083_A-0031-20 "Binary input 8f" (config.h, hardwareVersion[1]). */
constexpr uint32_t SPI_CHANNELS = 8;
/** P-5002 debounce time of images/bi8_defaults.eep.txt, 0x44d4 = 001E. */
constexpr uint32_t SPI_DEBOUNCE_MS = 30;
/** P-6296 start-up timeout of images/bi8_defaults.eep.txt, 0x46a6 = 0001 s. */
constexpr uint32_t SPI_STARTUP_MS = 1000;

/** The image images/bi8_defaults.eep.txt: every channel switches, rising edge ON, start-up time 1 s. */
EepromImage loadSpiImage();
/** As loadSpiImage(), with the start-up timeout P-6296 set to 0 s. */
EepromImage loadSpiImageWithoutStartUpTime();

/** Inputs at the begin of the power-up and one change of them during the start-up time. */
struct SpiPowerUp
{
    uint8_t inputs = 0;        //!< levels of the inputs at the begin of the power-up, bit n = input n
    uint8_t changedInputs = 0; //!< levels from changeAtMs on
    uint32_t changeAtMs = 0;   //!< time of the change after the begin of the power-up, 0 = no change
    uint32_t ledsAtMs = 0;     //!< time after the begin of the power-up at which ledsInStartUp() is taken, 0 = never
};

/**
 * @brief The in16 application of the variant BI8_2TE_SPI on the host: inputs of the 2TE board in, sent telegrams and
 *        LEDs out.
 * @details Starts the application on an image of the application M-0083_A-0031-20 with ScenarioDevice of tests/common
 *          and the boards of spi_2te_board.h. The telegrams of the power-up stay observable. Channel c (0 to 7) has
 *          the objects 5c to 5c + 4; the image links object 5c to the group address 3/1/c. Time only passes in
 *          runFor(), in steps of 1 ms.
 */
class In16SpiDevice : public ScenarioDevice
{
public:
    explicit In16SpiDevice(const EepromImage& image, const SpiPowerUp& powerUp = SpiPowerUp());

    // --- steps ---
    /** The inputs of the board change to these levels, the application cycle runs once. */
    void setInputs(uint8_t levels);
    /** Lets the time pass in steps of 1 ms. */
    void runFor(uint32_t milliseconds);

    // --- observations ---
    /** Values of the group writes on the group address of the switch object 5c of channel c. */
    [[nodiscard]] std::vector<unsigned> sentOn(uint32_t channel) const;
    /** Value of the switch object 5c of channel c in the device. */
    [[nodiscard]] uint32_t switchObjectValue(uint32_t channel) const;
    /** The LEDs of the board at SpiPowerUp::ledsAtMs. */
    [[nodiscard]] uint8_t ledsInStartUp() const;

private:
    In16TestFixture fixture;
    uint8_t startUpLeds = 0;
};

#endif /* IN16_SPI_DEVICE_H_ */
