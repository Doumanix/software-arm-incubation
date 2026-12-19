/*
 *  catalog_startup.cpp - Scenario catalogue in8, groups W (bus voltage return) and R (telegram rate limit)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in8_device.h"
#include "catch.hpp"

// Source D: Jung technical documentation en_2114reg_2118reg_2126reg_td.pdf, pages as given per scenario.
// Source V: ETS product database ets2.vd_ of the Jung 2118, parameter IDs as given per scenario.
// The power-up is the start of the application with an EEPROM image; the clock counts from its begin
// (PowerUpTelegrams::Keep). Sets A to D delay the reaction by 3 * 130 ms, set F by 3 * 1.04 s.

namespace
{
    constexpr unsigned DelaySetsAtoE = catalogTime(0, 3); //!< 0x1FE upper half 0, 0x1D4 = 03
    constexpr unsigned DelaySetF = catalogTime(3, 3);     //!< 0x1FE = 30, 0x1D4 = 03
    constexpr unsigned EdgeDistanceMs = 200;              //!< R-02, R-03: 40 edges 200 ms apart
    constexpr unsigned EdgeCount = 40;
    constexpr unsigned RateLimitPer17s = 30;              //!< set F: 0x1D3 = 1E

    /** Bit of input n in PowerUpInputs::highMask. */
    constexpr unsigned inputHigh(unsigned input)
    {
        return 1u << (input - 1);
    }

    /** 40 edges at the input, the first one rising at the given clock time. */
    void toggleInput(In8Device& dev, unsigned input, unsigned firstEdgeMs)
    {
        for (unsigned k = 0; k < EdgeCount; k++)
        {
            dev.edgeAt(input, (k % 2) == 0, firstEdgeMs + k * EdgeDistanceMs);
        }
    }
} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// 4.4 W bus voltage return
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("W-01 input 5 sends ON on both objects after the power-up delay", "[in8][katalog][w]")
{
    // Source: D p. 115, V 161921; catalogue 4.4 W-01
    GIVEN("set A")
    {
        WHEN("the device starts")
        {
            In8Device dev(In8Config::setA(), PowerUpTelegrams::Keep);

            THEN("after 390 ms object 4 is 1 and object 12 is 1")
            {
                REQUIRE(dev.sentOn(primaryObject(5)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(secondaryObject(5)) == std::vector<unsigned>{1});
                const unsigned time = dev.sentTimesOn(primaryObject(5))[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, DelaySetsAtoE));
                REQUIRE(dev.sentTimesOn(secondaryObject(5))[0] == time);
            }
        }
    }
}

SCENARIO("W-02 input 6 sends OFF on both objects after the power-up delay", "[in8][katalog][w]")
{
    // Source: D p. 115, V 161921; catalogue 4.4 W-02
    GIVEN("set A")
    {
        WHEN("the device starts")
        {
            In8Device dev(In8Config::setA(), PowerUpTelegrams::Keep);

            THEN("object 5 is 0 and object 13 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(6)) == std::vector<unsigned>{0});
                REQUIRE(dev.sentOn(secondaryObject(6)) == std::vector<unsigned>{0});
            }
        }
    }
}

SCENARIO("W-03 input 7 sends the commands of its current edge after the power-up delay", "[in8][katalog][w]")
{
    // Source: V 161921, decision F2 (command of the matching edge per object); catalogue 4.4 W-03.
    // Input 7 is 1: x.1 rising edge ON, x.2 rising edge OFF (P2 = 96).
    GIVEN("set A and input 7 is 1")
    {
        PowerUpInputs inputs;
        inputs.highMask = inputHigh(7);

        WHEN("the device starts")
        {
            In8Device dev(In8Config::setA(), PowerUpTelegrams::Keep, inputs);

            THEN("object 6 is 1 and object 14 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(7)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(secondaryObject(7)) == std::vector<unsigned>{0});
            }
        }
    }
}

SCENARIO("W-04 inputs 1 to 4 send nothing after the power-up", "[in8][katalog][w]")
{
    // Source: V 161921 (no reaction); catalogue 4.4 W-04
    GIVEN("set A")
    {
        WHEN("the device starts")
        {
            In8Device dev(In8Config::setA(), PowerUpTelegrams::Keep);

            THEN("no telegram of inputs 1 to 4")
            {
                REQUIRE(dev.sentCountOn(primaryObject(1), primaryObject(4)) == 0);
                REQUIRE(dev.sentCountOn(secondaryObject(1), secondaryObject(4)) == 0);
            }
        }
    }
}

SCENARIO("W-05 no telegram before the power-up delay of 3.12 s", "[in8][katalog][w]")
{
    // Source: D p. 115 ("time has to be elapsed"), V 161504/161505; catalogue 4.4 W-05
    GIVEN("set F")
    {
        WHEN("the device starts and 4 s pass")
        {
            In8Device dev(In8Config::setF(), PowerUpTelegrams::Keep);
            dev.runUntil(4000);

            THEN("the first telegram comes after 3.12 s, object 1 is 1")
            {
                const unsigned first = dev.firstSentTime();
                CAPTURE(first);
                REQUIRE(withinCatalogTolerance(first, DelaySetF));
                REQUIRE(dev.sentOn(primaryObject(2)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentTimesOn(primaryObject(2))[0] == first);
            }
        }
    }
}

SCENARIO("W-06 an edge during the power-up delay is ignored", "[in8][katalog][w][.][in8-abweichung]")
{
    // Source: D p. 115 ("edges ... ignored"); catalogue 4.4 W-06
    // Deviation of the product: setup() waits for the delay (app_main.cpp:158), debounces once (:166), and loop() then
    // reports the edge from the delay (:189), so input 3 sends object 2 = 1 and object 10 = 0 after the power-up.
    GIVEN("set F and input 3 is 0")
    {
        PowerUpInputs inputs;
        inputs.changeInput = 3;
        inputs.changeAtMs = 1000;

        WHEN("input 3 changes to 1 at 1 s after the begin of the power-up")
        {
            In8Device dev(In8Config::setF(), PowerUpTelegrams::Keep, inputs);
            dev.runUntil(4000);

            THEN("also after 3.12 s there is no telegram of input 3")
            {
                REQUIRE(dev.sentOn(primaryObject(3)).empty());
                REQUIRE(dev.sentOn(secondaryObject(3)).empty());
            }
        }
    }
}

SCENARIO("W-07 an input that is 1 at the power-up sends its state exactly once", "[in8][katalog][w]")
{
    // Source: D p. 115; catalogue 4.4 W-07 (stage 1; stage 2 with the 2TE variant, catalogue section 7)
    GIVEN("set F and input 1 is 1 already at the power-up")
    {
        PowerUpInputs inputs;
        inputs.highMask = inputHigh(1);

        WHEN("the device starts and 4 s pass")
        {
            In8Device dev(In8Config::setF(), PowerUpTelegrams::Keep, inputs);
            dev.runUntil(4000);

            THEN("object 0 is 1 and object 8 is 0 exactly once, no further edge reaction")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(secondaryObject(1)) == std::vector<unsigned>{0});
            }
        }
    }
}

SCENARIO("W-08 dimming input 2 sends ON after the power-up", "[in8][katalog][w][.][in8-abweichung]")
{
    // Source: V 161897/162371/162372 ("EIN-Telegramm" = P2.7 0, P3.7 1); catalogue 4.4 W-08
    // Deviation of the product: dimSetup() sends ON for P2.7 and OFF for P3.7 (dimmer.cpp:110, 112), the other way
    // round than V; object 1 is 0.
    GIVEN("set B")
    {
        WHEN("the device starts")
        {
            In8Device dev(In8Config::setB(), PowerUpTelegrams::Keep);

            THEN("object 1 is 1")
            {
                REQUIRE(dev.sentOn(primaryObject(2)) == std::vector<unsigned>{1});
            }
        }
    }
}

SCENARIO("W-09 dimming input 3 sends OFF after the power-up", "[in8][katalog][w][.][in8-abweichung]")
{
    // Source: V 161897/162367/162368 ("AUS-Telegramm" = P2.7 1, P3.7 0); catalogue 4.4 W-09
    // Deviation of the product: dimSetup() sends ON for P2.7 (dimmer.cpp:110); object 2 is 1.
    GIVEN("set B")
    {
        WHEN("the device starts")
        {
            In8Device dev(In8Config::setB(), PowerUpTelegrams::Keep);

            THEN("object 2 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(3)) == std::vector<unsigned>{0});
            }
        }
    }
}

SCENARIO("W-10 blind input 2 sends UP after the power-up", "[in8][katalog][w][.][in8-abweichung]")
{
    // Source: V 162221, DPT 1.008 (UP = 0); catalogue 4.4 W-10
    // Deviation of the product: jaloSetup() sends 1 for UP (jalo.cpp:101); object 9 is 1.
    GIVEN("set C")
    {
        WHEN("the device starts")
        {
            In8Device dev(In8Config::setC(), PowerUpTelegrams::Keep);

            THEN("object 9 is 0 (UP)")
            {
                REQUIRE(dev.sentOn(secondaryObject(2)) == std::vector<unsigned>{0});
            }
        }
    }
}

SCENARIO("W-11 blind input 3 sends DOWN after the power-up", "[in8][katalog][w][.][in8-abweichung]")
{
    // Source: V 162221, DPT 1.008 (DOWN = 1); catalogue 4.4 W-11
    // Deviation of the product: jaloSetup() sends 0 for DOWN (jalo.cpp:100); object 10 is 0.
    GIVEN("set C")
    {
        WHEN("the device starts")
        {
            In8Device dev(In8Config::setC(), PowerUpTelegrams::Keep);

            THEN("object 10 is 1 (DOWN)")
            {
                REQUIRE(dev.sentOn(secondaryObject(3)) == std::vector<unsigned>{1});
            }
        }
    }
}

SCENARIO("W-12 dim encoder input 1 sends the value of the rising edge after the power-up", "[in8][katalog][w]")
{
    // Source: V 164091; catalogue 4.4 W-12
    GIVEN("set D")
    {
        WHEN("the device starts")
        {
            In8Device dev(In8Config::setD(), PowerUpTelegrams::Keep);

            THEN("object 0 is 100")
            {
                REQUIRE(dev.sentOn(primaryObject(1)) == std::vector<unsigned>{100});
            }
        }
    }
}

SCENARIO("W-13 dim encoder input 3 sends the value of its current state after the power-up",
         "[in8][katalog][w][.][in8-abweichung]")
{
    // Source: V 164102; catalogue 4.4 W-13. Input 3 is 0: value of the falling edge.
    // Deviation of the product: dimEncChannelChanged() reads the kind of sending from P1 bits 7..6 (dimEncoder.cpp:33);
    // the ETS sets only P1.7, kind 2 sends on no edge, object 2 sends nothing.
    GIVEN("set D and input 3 is 0")
    {
        WHEN("the device starts")
        {
            In8Device dev(In8Config::setD(), PowerUpTelegrams::Keep);

            THEN("object 2 is 20")
            {
                REQUIRE(dev.sentOn(primaryObject(3)) == std::vector<unsigned>{20});
            }
        }
    }
}

SCENARIO("W-14 dim encoder input 4 sends its value once and does not change it without a pressed input",
         "[in8][katalog][w][.][in8-abweichung]")
{
    // Source: V 164091; catalogue 4.4 W-14
    // Deviation of the product: the reaction 'like rising edge' starts the change timer of 5 s without a pressed input
    // (dimEncoder.cpp:58, params.h:106); object 3 steps down from 100 by 5 every 1.56 s.
    GIVEN("set D and input 4 is 0")
    {
        WHEN("the device starts and 10 s pass")
        {
            In8Device dev(In8Config::setD(), PowerUpTelegrams::Keep);
            dev.runUntil(10000);

            THEN("object 3 is 100 once, then nothing")
            {
                REQUIRE(dev.sentOn(primaryObject(4)) == std::vector<unsigned>{100});
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.5 R telegram rate limit
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("R-01 an edge within the first 17 s is sent while the limit is not reached", "[in8][katalog][r]")
{
    // Source: D p. 115, decision F4 (at most N telegrams per 17 s from the return, excess ones are
    // discarded); catalogue 4.5 R-01. Set F allows 30 telegrams per 17 s.
    GIVEN("set F after the power-up")
    {
        In8Device dev(In8Config::setF(), PowerUpTelegrams::Keep);
        dev.runUntil(5000);
        REQUIRE(dev.sentCount() <= RateLimitPer17s);
        const size_t powerUpTelegrams = dev.sentCount();

        WHEN("input 3 rises at 5 s")
        {
            dev.setInput(3, true);

            THEN("object 2 is 1 and object 10 is 0")
            {
                REQUIRE(dev.sentOn(primaryObject(3)) == std::vector<unsigned>{1});
                REQUIRE(dev.sentOn(secondaryObject(3)) == std::vector<unsigned>{0});
                REQUIRE(dev.sentCount() == powerUpTelegrams + 2);
            }
        }
    }
}

SCENARIO("R-02 at most 30 telegrams per 17 s", "[in8][katalog][r][.][in8-abweichung]")
{
    // Source: D p. 110, V 161587, F4; catalogue 4.5 R-02. The 40 edges from 20 s on lie in the second period of
    // 17 s after the return (17 s to 34 s).
    // Deviation of the product: the application has no telegram rate limit (catalogue section 6, 0x110 and 0x1D3 not
    // read); all 80 telegrams are sent.
    GIVEN("set F, 20 s after the power-up")
    {
        In8Device dev(In8Config::setF(), PowerUpTelegrams::Keep);
        dev.runUntil(20000);
        dev.clearSent();

        WHEN("input 3 has 40 edges 200 ms apart")
        {
            toggleInput(dev, 3, 20000 + CatalogDebounceMs);
            dev.runUntil(34000 - 1);

            THEN("at most 30 telegrams are sent")
            {
                CAPTURE(dev.sentCount());
                REQUIRE(dev.sentCount() <= RateLimitPer17s);
            }
        }
    }
}

SCENARIO("R-03 without rate limit every edge is sent", "[in8][katalog][r]")
{
    // Source: V 161503 (rate limit disabled in set A); catalogue 4.5 R-03
    GIVEN("set A")
    {
        In8Device dev(In8Config::setA());

        WHEN("input 1 has 40 edges 200 ms apart")
        {
            toggleInput(dev, 1, CatalogDebounceMs);

            THEN("40 telegrams on object 0 and 40 on object 8")
            {
                REQUIRE(dev.sentOn(primaryObject(1)).size() == EdgeCount);
                REQUIRE(dev.sentOn(secondaryObject(1)).size() == EdgeCount);
            }
        }
    }
}
