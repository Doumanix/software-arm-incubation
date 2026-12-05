/*
 *  logic_truth_table.cpp - Truth table of the logic object behind a switch-on delay
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8.h"
#include "out8_scenario.h"
#include "catch.hpp"
#include <iterator>

// The logic combines the logic object with the output of the time function (function diagram, p. 296). With a
// switch-on delay that output is still off while the delay runs and follows the switching object afterwards.
// "UND mit Rückführung" resets the switching object when it is set while the logic object is 0 (p. 300).
// Each row starts the device anew; the logic object is 0 after the start.

namespace
{
    constexpr unsigned Output = 1;
    constexpr unsigned LogicObject = 1; //!< additional function 1
    constexpr uint8_t DelayFactor = 2;  //!< 2 x 130 ms
    constexpr unsigned DelayMs = DelayFactor * TimeBaseMs;
    constexpr unsigned MarginMs = 10; //!< distance of the check from the end of the delay

    enum class Order
    {
        LogicFirst,    //!< logic object, then switching object
        SwitchingFirst //!< switching object, then logic object
    };

    struct TruthTableRow
    {
        LogicFunction logic;
        Order order;
        unsigned switching;    //!< value received by the switching object
        unsigned logicInput;   //!< value received by the logic object
        bool closedInDelay;    //!< contact while the switch-on delay runs
        bool closedAfterDelay; //!< contact when the switch-on delay has expired
    };

    // clang-format off
    constexpr TruthTableRow TruthTable[] = {
        // logic                         order                  S  L  in delay  after delay
        {LogicFunction::Or,              Order::LogicFirst,     0, 0, false,    false},
        {LogicFunction::Or,              Order::LogicFirst,     1, 0, false,    true },
        {LogicFunction::Or,              Order::LogicFirst,     0, 1, true,     true },
        {LogicFunction::Or,              Order::LogicFirst,     1, 1, true,     true },
        {LogicFunction::Or,              Order::SwitchingFirst, 0, 0, false,    false},
        {LogicFunction::Or,              Order::SwitchingFirst, 1, 0, false,    true },
        {LogicFunction::Or,              Order::SwitchingFirst, 0, 1, true,     true },
        {LogicFunction::Or,              Order::SwitchingFirst, 1, 1, true,     true },
        {LogicFunction::And,             Order::LogicFirst,     0, 0, false,    false},
        {LogicFunction::And,             Order::LogicFirst,     1, 0, false,    false},
        {LogicFunction::And,             Order::LogicFirst,     0, 1, false,    false},
        {LogicFunction::And,             Order::LogicFirst,     1, 1, false,    true },
        {LogicFunction::And,             Order::SwitchingFirst, 0, 0, false,    false},
        {LogicFunction::And,             Order::SwitchingFirst, 1, 0, false,    false},
        {LogicFunction::And,             Order::SwitchingFirst, 0, 1, false,    false},
        {LogicFunction::And,             Order::SwitchingFirst, 1, 1, false,    true },
        {LogicFunction::AndWithFeedback, Order::LogicFirst,     0, 0, false,    false},
        {LogicFunction::AndWithFeedback, Order::LogicFirst,     1, 0, false,    false},
        {LogicFunction::AndWithFeedback, Order::LogicFirst,     0, 1, false,    false},
        {LogicFunction::AndWithFeedback, Order::LogicFirst,     1, 1, false,    true },
        // the switching 1 arrives while the logic object is still 0 and is reset
        {LogicFunction::AndWithFeedback, Order::SwitchingFirst, 0, 0, false,    false},
        {LogicFunction::AndWithFeedback, Order::SwitchingFirst, 1, 0, false,    false},
        {LogicFunction::AndWithFeedback, Order::SwitchingFirst, 0, 1, false,    false},
        {LogicFunction::AndWithFeedback, Order::SwitchingFirst, 1, 1, false,    false},
    };
    // clang-format on
} // namespace

TEST_CASE_METHOD(Out8TestFixture, "OUT8 - Logic truth table", "[LOGIC][TIME]")
{
    const TruthTableRow row = GENERATE(from_range(std::begin(TruthTable), std::end(TruthTable)));
    INFO("logic " << static_cast<unsigned>(row.logic) << ", logic object first " << (row.order == Order::LogicFirst)
                  << ", switching " << row.switching << ", logic object " << row.logicInput);

    Out8Scenario device;
    device.start(Out8Parameters()
                         .switchOnDelay(Output, DelayFactor)
                         .additionalFunction(LogicObject, Output, AdditionalFunction::Logic, row.logic));
    if (row.order == Order::LogicFirst)
    {
        device.receiveAdditional(LogicObject, row.logicInput);
        device.receiveSwitching(Output, row.switching);
    }
    else
    {
        device.receiveSwitching(Output, row.switching);
        device.receiveAdditional(LogicObject, row.logicInput);
    }
    REQUIRE(device.contactClosed(Output) == row.closedInDelay);
    device.advanceTime(DelayMs + MarginMs);
    REQUIRE(device.contactClosed(Output) == row.closedAfterDelay);
}
