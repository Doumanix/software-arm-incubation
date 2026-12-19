/*
 *  catalog_dim_encoder.cpp - Scenario catalogue in8, groups DW (dim encoder) and DWS (lock of dim encoder inputs)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in8_device.h"
#include "catch.hpp"

// Source D: Jung technical documentation en_2114reg_2118reg_2126reg_td.pdf, pages as given per scenario.
// Source V: ETS product database ets2.vd_ of the Jung 2118, parameter IDs as given per scenario.
// Set D: input 1 sends 100 on the rising edge, bus return like rising edge; input 2 sends 50 on the falling edge;
// input 3 switch 200/20, bus return current state; input 4 sends 100 on the rising edge, value change by 5 every
// 520 ms * 3, bus return like rising edge; input 5 rising 100, locked = 1, begin like rising edge; input 6 switch
// 200/20, locked = 0, begin like rising edge, end current state. The value object c is a 1 byte object.

namespace
{
    constexpr uint32_t CHANGE_START_MS = 5000;           //!< assumption: value change starts after 5 s
    constexpr uint32_t CHANGE_STEP_MS = catalogTime(2, 3); //!< 0x1F8 = 02 (520 ms), factor 3 (P3 = 03)
    constexpr int32_t CHANGE_STEP = 5;                      //!< P0 bits 7..4 of input 4
    constexpr uint32_t SHORT_PRESS_MS = 300;
    constexpr uint32_t PAUSE_MS = 500;

    /** Input n rises and falls after the given time; the clock shows 0 at the rising edge. */
    void press(In8Device& dev, uint32_t input, uint32_t durationMs)
    {
        dev.setInput(input, true);
        dev.resetClock();
        dev.edgeAt(input, false, durationMs);
    }

    /**
     * @brief Checks one long press of input 4: the value of the rising edge at 0, the first change after 5 s, then a
     *        change by 5 every 1.56 s in one direction.
     * @return the direction of the change, +5 or -5
     */
    int32_t requireValueChange(const In8Device& dev)
    {
        const std::vector<uint32_t> values = dev.sentOn(primaryObject(4));
        const std::vector<uint32_t> times = dev.sentTimesOn(primaryObject(4));
        REQUIRE(values.size() >= 3);
        REQUIRE(times[0] == 0);
        CAPTURE(times[1]);
        REQUIRE(withinCatalogTolerance(times[1], CHANGE_START_MS));
        const int32_t step = static_cast<int32_t>(values[1]) - static_cast<int32_t>(values[0]);
        REQUIRE(((step == CHANGE_STEP) || (step == -CHANGE_STEP)));
        for (size_t k = 2; k < values.size(); k++)
        {
            CAPTURE(k, values[k - 1], values[k], times[k - 1], times[k]);
            REQUIRE(static_cast<int32_t>(values[k]) - static_cast<int32_t>(values[k - 1]) == step);
            REQUIRE(withinCatalogTolerance(times[k] - times[k - 1], CHANGE_STEP_MS));
        }
        return step;
    }
} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// 4.11 DW dim encoder
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("DW-01 the value is sent once on the rising edge", "[in8][katalog][dw]")
{
    // Source: D p. 110, V 164088
    GIVEN("set D")
    {
        In8Device dev(In8Config::setD());

        WHEN("input 1 rises, is held for 10 s and falls")
        {
            press(dev, 1, 10000);
            dev.runFor(PAUSE_MS);

            THEN("object 0 is 100 once at the rising edge")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == std::vector<uint32_t>{100});
                REQUIRE(dev.sentTimesOn(primaryObject(1)) == std::vector<uint32_t>{0});
            }
        }
    }
}

SCENARIO("DW-02 a normally closed contact sends its value on the falling edge", "[in8][katalog][dw][.][in8-abweichung]")
{
    // Source: D p. 110 ("normally-closed"), V 164085
    // Deviation of the product: dimEncChannelChanged() reads the kind of sending from P1 bits 7..6 (dimEncoder.cpp:33);
    // the ETS sets only P1.7, kind 2 sends on no edge, object 1 sends nothing.
    GIVEN("set D")
    {
        In8Device dev(In8Config::setD());

        WHEN("input 2 rises and falls")
        {
            press(dev, 2, SHORT_PRESS_MS);
            dev.runFor(PAUSE_MS);

            THEN("only on the falling edge object 1 is 50")
            {
                REQUIRE(dev.sentOn(primaryObject(2)) == std::vector<uint32_t>{50});
                REQUIRE(dev.sentTimesOn(primaryObject(2)) == std::vector<uint32_t>{SHORT_PRESS_MS});
            }
        }
    }
}

SCENARIO("DW-03 a switch sends one value per edge", "[in8][katalog][dw][.][in8-abweichung]")
{
    // Source: D p. 110 ("switch"), V 164069/164072
    // Deviation of the product: dimEncChannelChanged() reads the kind of sending from P1 bits 7..6 (dimEncoder.cpp:33);
    // the ETS sets only P1.7, kind 2 sends on no edge, object 2 sends nothing.
    GIVEN("set D")
    {
        In8Device dev(In8Config::setD());

        WHEN("input 3 rises and falls")
        {
            press(dev, 3, SHORT_PRESS_MS);
            dev.runFor(PAUSE_MS);

            THEN("object 2 is 200, then 20")
            {
                REQUIRE(dev.sentOn(primaryObject(3)) == (std::vector<uint32_t>{200, 20}));
            }
        }
    }
}

SCENARIO("DW-04 a long press changes the value after 5 s, the direction alternates", "[in8][katalog][dw]")
{
    // Source: D p. 110, V 166343/166340, assumption: 5 s, alternating direction
    GIVEN("set D")
    {
        In8Device dev(In8Config::setD());

        WHEN("input 4 is held for 20 s, twice")
        {
            press(dev, 4, 20000);
            dev.runFor(PAUSE_MS);
            const int32_t first = requireValueChange(dev);
            dev.clearSent();
            press(dev, 4, 20000);
            dev.runFor(PAUSE_MS);
            const int32_t second = requireValueChange(dev);

            THEN("the value changes by 5 every 1.56 s from 5 s on, the second time in the other direction")
            {
                REQUIRE(second == -first);
            }
        }
    }
}

SCENARIO("DW-05 after a value change a short press sends the changed value", "[in8][katalog][dw]")
{
    // Source: D p. 110 ("value changing")
    GIVEN("set D and input 4 changed its value to x")
    {
        In8Device dev(In8Config::setD());
        press(dev, 4, CHANGE_START_MS + 2 * CHANGE_STEP_MS + 100);
        dev.runFor(PAUSE_MS);
        const std::vector<uint32_t> values = dev.sentOn(primaryObject(4));
        REQUIRE(values.size() >= 3);
        const uint32_t x = values.back();
        REQUIRE(x != 100);
        dev.clearSent();

        WHEN("input 4 is pressed shortly")
        {
            press(dev, 4, SHORT_PRESS_MS);
            dev.runFor(PAUSE_MS);

            THEN("object 3 is x")
            {
                REQUIRE(dev.sentOn(primaryObject(4)) == std::vector<uint32_t>{x});
            }
        }
    }
}

SCENARIO("DW-06 the value change stops at the limit", "[in8][katalog][dw]")
{
    // Source: none in D or V
    GIVEN("set D")
    {
        In8Device dev(In8Config::setD());

        WHEN("input 4 is held until the value reaches its limit and 10 s longer")
        {
            // From 100 by 5: at most (255 - 100) / 5 = 31 changes after the start of 5 s
            const uint32_t limitReachedMs =
                    CHANGE_START_MS + 31 * CHANGE_STEP_MS * (100 + CATALOG_TOLERANCE_PERCENT) / 100;
            dev.setInput(4, true);
            dev.resetClock();
            dev.runUntil(limitReachedMs + 10000);

            THEN("the value stays at 0 or 255 and no further telegrams are sent")
            {
                const std::vector<uint32_t> values = dev.sentOn(primaryObject(4));
                const std::vector<uint32_t> times = dev.sentTimesOn(primaryObject(4));
                REQUIRE(values.size() >= 2);
                const uint32_t last = values.back();
                REQUIRE(((last == 0) || (last == 255)));
                REQUIRE(values[values.size() - 2] != last);
                REQUIRE(times.back() <= limitReachedMs);
            }
        }
    }
}

SCENARIO("DW-07 every short press sends the value", "[in8][katalog][dw]")
{
    // Source: D p. 110
    GIVEN("set D")
    {
        In8Device dev(In8Config::setD());

        WHEN("input 1 is pressed shortly twice")
        {
            press(dev, 1, SHORT_PRESS_MS);
            dev.runFor(PAUSE_MS);
            press(dev, 1, SHORT_PRESS_MS);
            dev.runFor(PAUSE_MS);

            THEN("object 0 is 100 twice")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == (std::vector<uint32_t>{100, 100}));
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.12 DWS lock of dim encoder inputs
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("DWS-01 lock begin sends the value of the rising edge", "[in8][katalog][dws]")
{
    // Source: D p. 115, V 166415
    GIVEN("set D")
    {
        In8Device dev(In8Config::setD());

        WHEN("object 20 receives 1")
        {
            dev.receiveObject(lockObject(5), 1);

            THEN("object 4 is 100")
            {
                REQUIRE(dev.sentOn(primaryObject(5)) == std::vector<uint32_t>{100});
            }
        }
    }
}

SCENARIO("DWS-02 a locked input ignores its edges, lock end without action sends nothing", "[in8][katalog][dws]")
{
    // Source: D p. 115
    GIVEN("set D after DWS-01")
    {
        In8Device dev(In8Config::setD());
        dev.receiveObject(lockObject(5), 1);
        dev.clearSent();

        WHEN("input 5 rises, then object 20 receives 0")
        {
            dev.setInput(5, true);
            dev.runFor(PAUSE_MS);
            dev.receiveObject(lockObject(5), 0);
            dev.runFor(PAUSE_MS);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentOn(primaryObject(5)).empty());
            }
        }
    }
}

SCENARIO("DWS-03 lock = 0: lock begin sends the value of the rising edge, the edge is ignored",
         "[in8][katalog][dws][.][in8-abweichung]")
{
    // Source: D p. 115, V 166089
    // Deviation of the product: the lock begin calls dimEncChannelChanged() with kind 2 from P1 bits 7..6
    // (dimEncoder.cpp:33), which sends on no edge; object 5 sends nothing.
    GIVEN("set D")
    {
        In8Device dev(In8Config::setD());

        WHEN("object 21 receives 0, then input 6 rises")
        {
            dev.receiveObject(lockObject(6), 0);
            const std::vector<uint32_t> atLock = dev.sentOn(primaryObject(6));
            dev.clearSent();
            dev.setInput(6, true);
            dev.runFor(PAUSE_MS);

            THEN("object 5 is 200 at the lock begin, the edge sends nothing")
            {
                REQUIRE(atLock == std::vector<uint32_t>{200});
                REQUIRE(dev.sentOn(primaryObject(6)).empty());
            }
        }
    }
}

SCENARIO("DWS-04 lock end sends the value of the current state", "[in8][katalog][dws][.][in8-abweichung]")
{
    // Source: V wording
    // Deviation of the product: the lock end calls dimEncChannelChanged() with kind 2 from P1 bits 7..6
    // (dimEncoder.cpp:33), which sends on no edge; object 5 sends nothing.
    GIVEN("set D after DWS-03, input 6 is 1")
    {
        In8Device dev(In8Config::setD());
        dev.receiveObject(lockObject(6), 0);
        dev.setInput(6, true);
        dev.runFor(PAUSE_MS);
        dev.clearSent();

        WHEN("object 21 receives 1")
        {
            dev.receiveObject(lockObject(6), 1);

            THEN("object 5 is 200 (current state: rising)")
            {
                REQUIRE(dev.sentOn(primaryObject(6)) == std::vector<uint32_t>{200});
            }
        }
    }
}
