/*
 *  catalog_counter.cpp - Scenario catalogue in16, group ZA (counter), set E
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16_device.h"
#include "catch.hpp"

// Source H: MDT technical manual binary inputs BE, 7/2013 (MDT_THB_Binaereingang_01.pdf), pages as given per scenario.
// Set E (catalogue 3.2): counters on the rising edge A (send difference 5), on the falling edge B (1), on both edges C
// (3), on the rising edge D (300) and E (0); object 5c resets, object 5c + 3 holds the counter (4 byte). Decision F18:
// send difference 0 = never send, nothing is sent when the counter is reset, DPT 12.001 (4 byte, big-endian).

namespace
{
    constexpr unsigned PressMs = 100; //!< one operation: 100 ms pressed, then 100 ms released
    constexpr unsigned ReleaseMs = 100;

    void operate(In16Device& dev, char channel, unsigned times)
    {
        for (unsigned i = 0; i < times; i++)
        {
            dev.press(channel, PressMs);
            dev.runFor(ReleaseMs);
        }
    }
} // namespace

SCENARIO("ZA-01 A sends its counter at the fifth rising edge", "[in16][katalog][za]")
{
    // Source: H p. 34-35; catalogue 4.11 ZA-01
    GIVEN("set E")
    {
        In16Device dev('E');

        WHEN("A is operated 4 times")
        {
            operate(dev, 'A', 4);

            THEN("nothing is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }

            AND_WHEN("the fifth rising edge comes")
            {
                dev.setInput('A', true);

                THEN("object 3 is 5")
                {
                    REQUIRE(dev.sentDataOn(3) == std::vector<std::vector<uint8_t>>{counterData(5)});
                    REQUIRE(dev.sentCount() == 1);
                }
            }
        }
    }
}

SCENARIO("ZA-02 A sends its counter at every fifth operation", "[in16][katalog][za]")
{
    // Source: H p. 35 (periodically rising output value); catalogue 4.11 ZA-02
    GIVEN("set E")
    {
        In16Device dev('E');

        WHEN("A is operated 10 times")
        {
            operate(dev, 'A', 10);

            THEN("object 3 is 5 and 10")
            {
                REQUIRE(dev.sentDataOn(3) == std::vector<std::vector<uint8_t>>{counterData(5), counterData(10)});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("ZA-03 B counts on the falling edge", "[in16][katalog][za]")
{
    // Source: H p. 34-35; catalogue 4.11 ZA-03
    GIVEN("set E")
    {
        In16Device dev('E');

        WHEN("B is operated 3 times")
        {
            std::vector<size_t> afterRising;
            for (int i = 0; i < 3; i++)
            {
                dev.setInput('B', true);
                afterRising.push_back(dev.sentCount());
                dev.runFor(PressMs);
                dev.setInput('B', false);
                dev.runFor(ReleaseMs);
            }

            THEN("object 8 is 1, 2 and 3, each on the falling edge")
            {
                REQUIRE(afterRising == std::vector<size_t>{0, 1, 2});
                REQUIRE(dev.sentDataOn(8) ==
                        std::vector<std::vector<uint8_t>>{counterData(1), counterData(2), counterData(3)});
                REQUIRE(dev.sentCount() == 3);
            }
        }
    }
}

SCENARIO("ZA-04 C counts both edges", "[in16][katalog][za]")
{
    // Source: H p. 35 (two counts per operation); catalogue 4.11 ZA-04
    GIVEN("set E")
    {
        In16Device dev('E');

        WHEN("C is operated 3 times")
        {
            operate(dev, 'C', 3);

            THEN("object 13 is 3 and 6")
            {
                REQUIRE(dev.sentDataOn(13) == std::vector<std::vector<uint8_t>>{counterData(3), counterData(6)});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("ZA-05 object 0 = 1 resets the counter without a telegram", "[in16][katalog][za]")
{
    // Source: H p. 35, decision F18 (nothing is sent on the reset); catalogue 4.11 ZA-05
    GIVEN("set E, A operated 7 times")
    {
        In16Device dev('E');
        operate(dev, 'A', 7);
        dev.clearSent();

        WHEN("object 0 = 1 arrives, then A is operated 5 times")
        {
            dev.receiveObject(0, 1);
            dev.runFor(10);
            const size_t afterReset = dev.sentCount();
            operate(dev, 'A', 5);

            THEN("the counter is 0 without a telegram, then object 3 is 5")
            {
                REQUIRE(afterReset == 0);
                REQUIRE(dev.sentDataOn(3) == std::vector<std::vector<uint8_t>>{counterData(5)});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("ZA-06 object 0 = 0 resets the counter as well", "[in16][katalog][za]")
{
    // Source: H p. 35; catalogue 4.11 ZA-06 (as ZA-05, decision F18)
    GIVEN("set E, A operated 7 times")
    {
        In16Device dev('E');
        operate(dev, 'A', 7);
        dev.clearSent();

        WHEN("object 0 = 0 arrives, then A is operated 5 times")
        {
            dev.receiveObject(0, 0);
            dev.runFor(10);
            const size_t afterReset = dev.sentCount();
            operate(dev, 'A', 5);

            THEN("the counter is 0 without a telegram, then object 3 is 5")
            {
                REQUIRE(afterReset == 0);
                REQUIRE(dev.sentDataOn(3) == std::vector<std::vector<uint8_t>>{counterData(5)});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("ZA-07 D sends its counter with the send difference 300", "[in16][katalog][za]")
{
    // Source: H p. 34 (0-65535); catalogue 4.11 ZA-07
    GIVEN("set E")
    {
        In16Device dev('E');

        WHEN("D is operated 300 times")
        {
            operate(dev, 'D', 300);

            THEN("object 18 is 300 exactly once")
            {
                REQUIRE(dev.sentDataOn(18) == std::vector<std::vector<uint8_t>>{counterData(300)});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("ZA-08 E with the send difference 0 never sends", "[in16][katalog][za]")
{
    // Source: H p. 34, decision F18 (0 = never send); catalogue 4.11 ZA-08
    GIVEN("set E")
    {
        In16Device dev('E');

        WHEN("E is operated 3 times")
        {
            operate(dev, 'E', 3);

            THEN("nothing is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}
