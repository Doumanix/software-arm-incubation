/*
 *  channel_type.cpp - Channel type of the inputs: only an input of type switch sends
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in4_device.h"
#include "app_in4.h"
#include "catch.hpp"

// Two inputs share one type byte from EE_INPUT1_TYPE (params.h), 4 bits each: input 1 and 3 in the low half,
// input 2 and 4 in the high half. inputChanged() of app_in4.cpp sends only for CHANNEL_TYPE_SWITCH.

namespace
{
    constexpr uint32_t ON = 1;
    constexpr uint32_t OFF = 0;
    const std::vector<uint32_t> SENT_ON = {ON};
    const std::vector<uint32_t> SENT_OFF = {OFF};
} // namespace

SCENARIO("IN4 - all four inputs of type switch send on their primary object", "[in4][channel-type]")
{
    GIVEN("type switch on input 1 to 4")
    {
        const uint32_t input = GENERATE(1, 2, 3, 4);
        In4Device dev({CHANNEL_TYPE_SWITCH, CHANNEL_TYPE_SWITCH, CHANNEL_TYPE_SWITCH, CHANNEL_TYPE_SWITCH});

        WHEN("input " << input << " rises and falls")
        {
            dev.setInput(input, true);
            const std::vector<unsigned> rising =
                    dev.sentValues(objectAddress(primaryObject(input)), APCI_GROUP_VALUE_WRITE_PDU);
            const size_t sentOfOthers = dev.sentCount() - dev.sentCountOfInput(input);
            dev.clearSent();
            dev.setInput(input, false);

            THEN("its primary object sends ON and then OFF, no other input sends")
            {
                REQUIRE(rising == SENT_ON);
                REQUIRE(dev.sentValues(objectAddress(primaryObject(input)), APCI_GROUP_VALUE_WRITE_PDU) == SENT_OFF);
                REQUIRE(sentOfOthers == 0);
                REQUIRE(dev.sentCount() == dev.sentCountOfInput(input));
            }
        }
    }
}

SCENARIO("IN4 - switch in the low half, dimming in the high half of the type byte", "[in4][channel-type]")
{
    GIVEN("type switch on input 1 and 3, dimming on input 2 and 4")
    {
        In4Device dev({CHANNEL_TYPE_SWITCH, CHANNEL_TYPE_DIM, CHANNEL_TYPE_SWITCH, CHANNEL_TYPE_DIM});

        WHEN("all inputs rise")
        {
            for (uint32_t input = 1; input <= NUM_CHANNELS; input++)
            {
                dev.setInput(input, true);
            }

            THEN("only input 1 and 3 send")
            {
                REQUIRE(dev.sentValues(objectAddress(primaryObject(1)), APCI_GROUP_VALUE_WRITE_PDU) == SENT_ON);
                REQUIRE(dev.sentValues(objectAddress(primaryObject(3)), APCI_GROUP_VALUE_WRITE_PDU) == SENT_ON);
                REQUIRE(dev.sentCountOfInput(2) == 0);
                REQUIRE(dev.sentCountOfInput(4) == 0);
            }
        }
    }
}

SCENARIO("IN4 - dimming in the low half, switch in the high half of the type byte", "[in4][channel-type]")
{
    GIVEN("type dimming on input 1 and 3, switch on input 2 and 4")
    {
        In4Device dev({CHANNEL_TYPE_DIM, CHANNEL_TYPE_SWITCH, CHANNEL_TYPE_DIM, CHANNEL_TYPE_SWITCH});

        WHEN("all inputs rise")
        {
            for (uint32_t input = 1; input <= NUM_CHANNELS; input++)
            {
                dev.setInput(input, true);
            }

            THEN("only input 2 and 4 send")
            {
                REQUIRE(dev.sentValues(objectAddress(primaryObject(2)), APCI_GROUP_VALUE_WRITE_PDU) == SENT_ON);
                REQUIRE(dev.sentValues(objectAddress(primaryObject(4)), APCI_GROUP_VALUE_WRITE_PDU) == SENT_ON);
                REQUIRE(dev.sentCountOfInput(1) == 0);
                REQUIRE(dev.sentCountOfInput(3) == 0);
            }
        }
    }
}

SCENARIO("IN4 - an input without function sends nothing", "[in4][channel-type]")
{
    GIVEN("type no function on input 1 to 4")
    {
        In4Device dev({CHANNEL_TYPE_NONE, CHANNEL_TYPE_NONE, CHANNEL_TYPE_NONE, CHANNEL_TYPE_NONE});

        WHEN("all inputs rise and fall")
        {
            for (uint32_t input = 1; input <= NUM_CHANNELS; input++)
            {
                dev.setInput(input, true);
                dev.setInput(input, false);
            }

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}
