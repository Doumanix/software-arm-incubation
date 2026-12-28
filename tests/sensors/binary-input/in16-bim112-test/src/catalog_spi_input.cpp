/*
 *  catalog_spi_input.cpp - The inputs and LEDs of the in16 variant BI8_2TE_SPI (SpiInput) on the 2TE boards
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16_spi_device.h"
#include "spi_2te_board.h"
#include "catch.hpp"

// Hardware: sensors/binary-inputs/in8-bcu1/src/app_main.cpp (IN8_24V_2TE) reads the shift register after a pulse on
// its latch (scanIO()), bit n is channel n (readIO()), and sends the byte read to the 74HC595 of the LEDs
// (setLEDs()). Image: images/bi8_defaults.eep.txt, every channel switches (rising edge ON, falling edge nothing, as
// channel A of set A, scenarios S-01 and EP-01/EP-02 of catalog_switch.cpp).

namespace
{
    /** Tolerance of the debounce time, as CATALOG_MIN_TOLERANCE_MS of the scenarios (in16_device.h). */
    constexpr uint32_t TIME_TOLERANCE_MS = 2;
    /** Time in which an edge that stays is surely valid after the debounce time. */
    constexpr uint32_t EDGE_VALID_MS = SPI_DEBOUNCE_MS + TIME_TOLERANCE_MS;
    /** A pulse shorter than the debounce time, as in EP-01. */
    constexpr uint32_t SHORT_PULSE_MS = 20;
    /** Time to watch for telegrams after a step. */
    constexpr uint32_t WATCH_MS = 100;

    constexpr uint8_t ALL_INPUTS = 0xFF;
    constexpr uint8_t NO_INPUT = 0x00;
    /** Two patterns that set every input once and clear it once. */
    constexpr uint8_t PATTERN_A = 0xA5;
    constexpr uint8_t PATTERN_B = 0x5A;

    /** Time of the change in the start-up time of 1 s and the time the LEDs are looked at. */
    constexpr uint32_t CHANGE_IN_STARTUP_MS = 500;
    constexpr uint32_t LEDS_IN_STARTUP_MS = 900;

    constexpr uint8_t inputBit(const uint32_t channel)
    {
        return static_cast<uint8_t>(1u << channel);
    }
} // namespace

SCENARIO("SPI-01 every read of the shift register follows a pulse on its latch", "[in16][2te-spi]")
{
    GIVEN("the variant BI8_2TE_SPI with the default image")
    {
        WHEN("the device starts and runs for 100 ms")
        {
            In16SpiDevice dev(loadSpiImage());
            dev.runFor(WATCH_MS);

            THEN("it has read the inputs, each time after the latch went low and high again")
            {
                REQUIRE(spi2teBoard.reads() > WATCH_MS);
                REQUIRE(spi2teBoard.readsWithoutLoad() == 0);
            }
        }
    }
}

SCENARIO("SPI-02 each bit of the shift register switches its own channel", "[in16][2te-spi]")
{
    GIVEN("the variant BI8_2TE_SPI with the default image, all inputs 0")
    {
        In16SpiDevice dev(loadSpiImage());
        dev.runFor(WATCH_MS);
        dev.clearSent();

        WHEN("input c alone rises and falls, for c = 0 to 7")
        {
            THEN("channel c sends ON once on its switch object, no other channel sends")
            {
                for (uint32_t channel = 0; channel < SPI_CHANNELS; channel++)
                {
                    CAPTURE(channel);
                    dev.setInputs(inputBit(channel));
                    dev.runFor(EDGE_VALID_MS);
                    for (uint32_t other = 0; other < SPI_CHANNELS; other++)
                    {
                        CAPTURE(other);
                        if (other == channel)
                        {
                            REQUIRE(dev.sentOn(other) == std::vector<unsigned>{1});
                        }
                        else
                        {
                            REQUIRE(dev.sentOn(other) == std::vector<unsigned>{});
                        }
                    }
                    REQUIRE(dev.switchObjectValue(channel) == 1);
                    REQUIRE(dev.sentCount() == 1);

                    dev.setInputs(NO_INPUT);
                    dev.runFor(WATCH_MS);
                    REQUIRE(dev.sentCount() == 1);
                    dev.clearSent();
                }
            }
        }
    }
}

SCENARIO("SPI-03 the LEDs show the inputs just read", "[in16][2te-spi]")
{
    GIVEN("the variant BI8_2TE_SPI with the default image")
    {
        In16SpiDevice dev(loadSpiImage());

        WHEN("the inputs change to a pattern and then to its inverse")
        {
            THEN("after one application cycle the LEDs show each pattern, latched after the byte was sent")
            {
                dev.setInputs(PATTERN_A);
                REQUIRE(spi2teBoard.leds() == PATTERN_A);
                dev.setInputs(PATTERN_B);
                REQUIRE(spi2teBoard.leds() == PATTERN_B);
                REQUIRE(spi2teBoard.ledBytes() > 0);
                REQUIRE(spi2teBoard.ledBytesWhileLatchHigh() == 0);
            }
        }
    }
}

SCENARIO("SPI-04 the inputs read by SPI are debounced", "[in16][2te-spi]")
{
    GIVEN("the variant BI8_2TE_SPI with the default image, debounce time 30 ms")
    {
        In16SpiDevice dev(loadSpiImage());
        dev.runFor(WATCH_MS);
        dev.clearSent();

        WHEN("input 0 is 1 for 20 ms and then 0")
        {
            dev.setInputs(inputBit(0));
            dev.runFor(SHORT_PULSE_MS);
            dev.setInputs(NO_INPUT);
            dev.runFor(WATCH_MS);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }

        WHEN("input 0 changes to 1 and stays")
        {
            dev.setInputs(inputBit(0));

            THEN("channel 0 sends ON after the debounce time, not before")
            {
                dev.runFor(SPI_DEBOUNCE_MS - TIME_TOLERANCE_MS - 1);
                REQUIRE(dev.sentCount() == 0);
                dev.runFor(2 * TIME_TOLERANCE_MS + 1);
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("SPI-05 inputs that are 1 at power-up send nothing after the start", "[in16][2te-spi]")
{
    GIVEN("the default image without start-up time and all inputs 1 at the begin of the power-up")
    {
        SpiPowerUp powerUp;
        powerUp.inputs = ALL_INPUTS;

        WHEN("the device starts and runs for 100 ms")
        {
            In16SpiDevice dev(loadSpiImageWithoutStartUpTime(), powerUp);
            dev.runFor(WATCH_MS);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }

            AND_WHEN("input 0 falls and rises again")
            {
                dev.setInputs(ALL_INPUTS & ~inputBit(0));
                dev.runFor(WATCH_MS);
                dev.setInputs(ALL_INPUTS);
                dev.runFor(WATCH_MS);

                THEN("only channel 0 sends ON")
                {
                    REQUIRE(dev.sentOn(0) == std::vector<unsigned>{1});
                    REQUIRE(dev.sentCount() == 1);
                }
            }
        }
    }
}

SCENARIO("SPI-06 the inputs are read during the start-up time", "[in16][2te-spi]")
{
    GIVEN("the default image with the start-up time of 1 s, all inputs 0 at the begin of the power-up")
    {
        SpiPowerUp powerUp;
        powerUp.changedInputs = inputBit(0);
        powerUp.changeAtMs = CHANGE_IN_STARTUP_MS;
        powerUp.ledsAtMs = LEDS_IN_STARTUP_MS;

        WHEN("input 0 rises 500 ms after the begin of the power-up, then 100 ms pass after the start")
        {
            In16SpiDevice dev(loadSpiImage(), powerUp);
            dev.runFor(WATCH_MS);

            THEN("the LEDs show input 0 at 900 ms, and the edge in the start-up time is dropped as in W-10")
            {
                REQUIRE(dev.ledsInStartUp() == inputBit(0));
                REQUIRE(dev.sentCount() == 0);
                REQUIRE(spi2teBoard.readsWithoutLoad() == 0);
            }
        }
    }
}
