/*
 *  catalog_switch.cpp - Scenario catalogue in16, groups EP, S, Z, V, WS (set A) and GS (sets A, B)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16_device.h"
#include "catch.hpp"

// Source H: MDT technical manual binary inputs BE, 7/2013 (MDT_THB_Binaereingang_01.pdf), pages as given per scenario.
// Source P: ETS product database MDT_KP_BE_01_Binary_Input_V20a.knxprod, application M-0083_A-0030-20.
// Set A (catalogue 3.2): A switch rising ON, B falling OFF, C toggle rising (object 11 value for toggling), D toggle
// falling (object 16), E send state 1/0 with bus return, F send state 0/1 cyclic every 10 s, G switch-on delay 5 s,
// H switch-off delay 5 s, I value 10 rising, J value 100 falling, K value 10/100 both edges, L 2 bit 3/0, M 2 bit 2
// rising, N inactive, O/P grouped ON/OFF on object 70. Time 0 is the moment the edge is valid after the debounce time;
// the clock starts at the end of the device start-up time (decision F17).

// ---------------------------------------------------------------------------------------------------------------------
// 4.1 EP debouncing
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("EP-01 a pulse shorter than the debounce time sends nothing", "[in16][katalog][ep]")
{
    // Source: H p. 14-15, P 0x4574 (30 ms); catalogue 4.1 EP-01
    GIVEN("set A and A = 0")
    {
        In16Device dev('A');

        WHEN("A is 1 for 20 ms and then 0")
        {
            dev.setInputPin('A', true);
            dev.runFor(20);
            dev.setInputPin('A', false);
            dev.runFor(100);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

SCENARIO("EP-02 an input that stays sends after the debounce time", "[in16][katalog][ep]")
{
    // Source: H p. 14; catalogue 4.1 EP-02
    GIVEN("set A and A = 0")
    {
        In16Device dev('A');

        WHEN("A changes to 1 and stays")
        {
            dev.setInputPin('A', true);
            dev.resetClock();
            dev.runFor(CatalogDebounceMs + 20);

            THEN("30 ms after the edge object 0 is 1")
            {
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{1});
                const unsigned time = dev.sentTimesOn(0)[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, CatalogDebounceMs));
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.2 S switching and toggling
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("S-01 A sends ON on the rising edge and nothing on the falling edge", "[in16][katalog][s]")
{
    // Source: H p. 23; catalogue 4.2 S-01
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("A rises")
        {
            dev.setInput('A', true);

            THEN("object 0 is 1")
            {
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 1);
            }

            AND_WHEN("A falls 2 s later")
            {
                dev.clearSent();
                dev.runFor(2000);
                dev.setInput('A', false);
                dev.runFor(100);

                THEN("nothing is sent")
                {
                    REQUIRE(dev.sentCount() == 0);
                }
            }
        }
    }
}

SCENARIO("S-02 B sends OFF only on the falling edge", "[in16][katalog][s]")
{
    // Source: H p. 23, table 14; catalogue 4.2 S-02
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("B rises and falls")
        {
            dev.setInput('B', true);
            dev.runFor(100);
            REQUIRE(dev.sentCount() == 0);
            dev.setInput('B', false);

            THEN("only on the falling edge object 5 is 0")
            {
                REQUIRE(dev.sentOn(5) == std::vector<unsigned>{0});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("S-03 C toggles on the rising edge with value 0 for toggling", "[in16][katalog][s]")
{
    // Source: H p. 24; catalogue 4.2 S-03
    GIVEN("set A and object 11 = 0 from the bus")
    {
        In16Device dev('A');
        dev.receiveObject(11, 0);

        WHEN("C rises and falls")
        {
            dev.setInput('C', true);
            dev.runFor(100);
            dev.setInput('C', false);
            dev.runFor(100);

            THEN("on the rising edge object 10 is 1, nothing else")
            {
                REQUIRE(dev.sentOn(10) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("S-04 C toggles on the rising edge with value 1 for toggling", "[in16][katalog][s]")
{
    // Source: H p. 24-25; catalogue 4.2 S-04
    GIVEN("set A and object 11 = 1 from the bus")
    {
        In16Device dev('A');
        dev.receiveObject(11, 1);

        WHEN("C rises")
        {
            dev.setInput('C', true);

            THEN("object 10 is 0")
            {
                REQUIRE(dev.sentOn(10) == std::vector<unsigned>{0});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("S-05 own sending does not change the value for toggling", "[in16][katalog][s]")
{
    // Source: H p. 15, p. 25; catalogue 4.2 S-05
    GIVEN("set A, never a telegram on object 11")
    {
        In16Device dev('A');

        WHEN("C rises three times")
        {
            for (int i = 0; i < 3; i++)
            {
                dev.press('C', CatalogShortHoldMs);
                dev.runFor(300);
            }

            THEN("three times object 10 is 1")
            {
                REQUIRE(dev.sentOn(10) == std::vector<unsigned>{1, 1, 1});
                REQUIRE(dev.sentCount() == 3);
            }
        }
    }
}

SCENARIO("S-06 D toggles on the falling edge", "[in16][katalog][s]")
{
    // Source: H p. 24; catalogue 4.2 S-06
    GIVEN("set A and object 16 = 0 from the bus")
    {
        In16Device dev('A');
        dev.receiveObject(16, 0);

        WHEN("D rises and falls")
        {
            dev.setInput('D', true);
            dev.runFor(100);
            REQUIRE(dev.sentCount() == 0);
            dev.setInput('D', false);

            THEN("only on the falling edge object 15 is 1")
            {
                REQUIRE(dev.sentOn(15) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("S-07 an inactive channel sends nothing", "[in16][katalog][s]")
{
    // Source: H p. 16, p. 22 (inactive); catalogue 4.2 S-07
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("N rises and falls")
        {
            dev.press('N', CatalogShortHoldMs);
            dev.runFor(100);

            THEN("no telegram is sent")
            {
                REQUIRE(dev.sentCount() == 0);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.3 Z send state, cyclic
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("Z-01 E sends its state on both edges", "[in16][katalog][z]")
{
    // Source: H p. 26-27; catalogue 4.3 Z-01
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("E rises and falls")
        {
            dev.press('E', CatalogShortHoldMs);

            THEN("object 20 is 1, then 0")
            {
                REQUIRE(dev.sentOn(20) == std::vector<unsigned>{1, 0});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("Z-02 F sends the values of its parameters on both edges", "[in16][katalog][z]")
{
    // Source: H p. 27 (example 0/1); catalogue 4.3 Z-02
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("F rises and falls")
        {
            dev.press('F', CatalogShortHoldMs);

            THEN("object 25 is 0, then 1")
            {
                REQUIRE(dev.sentOn(25) == std::vector<unsigned>{0, 1});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("Z-03 F repeats its state every 10 s in the cycle since the start", "[in16][katalog][z]")
{
    // Source: H p. 26-27, decision F4 (cycle free from the start, the end of the start-up time by F17); catalogue 4.3
    // Z-03. The edge lies at 4 s, so that a cycle from the edge and a cycle from the start differ.
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("F rises at 4 s and the time runs until 39 s")
        {
            dev.edgeAt('F', true, 4000);
            dev.runUntil(39000);

            THEN("object 25 is 0 at 4 s and then at 10, 20 and 30 s")
            {
                REQUIRE(dev.sentOn(25) == std::vector<unsigned>{0, 0, 0, 0});
                const std::vector<unsigned> times = dev.sentTimesOn(25);
                CAPTURE(times);
                REQUIRE(withinCatalogTolerance(times[0], 4000));
                REQUIRE(withinCatalogTolerance(times[1], CatalogCycleMs));
                REQUIRE(withinCatalogTolerance(times[2], 2 * CatalogCycleMs));
                REQUIRE(withinCatalogTolerance(times[3], 3 * CatalogCycleMs));
            }
        }
    }
}

SCENARIO("Z-04 after the falling edge F repeats the new state in the cycle since the start",
         "[in16][katalog][z]")
{
    // Source: H p. 27, decision F4; catalogue 4.3 Z-04
    GIVEN("set A, F rose at 4 s and the cycle runs")
    {
        In16Device dev('A');
        dev.edgeAt('F', true, 4000);

        WHEN("F falls at 15 s and the time runs until 40 s")
        {
            dev.runUntil(15000 - CatalogDebounceMs - 1);
            dev.clearSent();
            dev.edgeAt('F', false, 15000);
            dev.runUntil(4 * CatalogCycleMs + CatalogCycleMs * CatalogTolerancePercent / 100);

            THEN("object 25 is 1 at once and at 20, 30 and 40 s")
            {
                REQUIRE(dev.sentOn(25) == std::vector<unsigned>{1, 1, 1, 1});
                const std::vector<unsigned> times = dev.sentTimesOn(25);
                CAPTURE(times);
                REQUIRE(withinCatalogTolerance(times[0], 15000));
                REQUIRE(withinCatalogTolerance(times[1], 2 * CatalogCycleMs));
                REQUIRE(withinCatalogTolerance(times[2], 3 * CatalogCycleMs));
                REQUIRE(withinCatalogTolerance(times[3], 4 * CatalogCycleMs));
            }
        }
    }
}

SCENARIO("Z-05 E without cyclic sending does not repeat", "[in16][katalog][z]")
{
    // Source: P d_SendCyclic off (K+0x20 = 0C); catalogue 4.3 Z-05
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("E rises and the time runs 60 s")
        {
            dev.setInput('E', true);
            dev.runFor(60000);

            THEN("only object 20 = 1, no repetition")
            {
                // F sends its cycle on object 25 meanwhile (Z-06)
                REQUIRE(dev.sentOn(20) == std::vector<unsigned>{1});
            }
        }
    }
}

SCENARIO("Z-06 the cycle sends the value of the input state also before the first edge", "[in16][katalog][z]")
{
    // Source: H p. 27 ("Zustand des Eingangs"); catalogue 4.3 Z-06
    GIVEN("set A, F = 0 since the start")
    {
        In16Device dev('A');

        WHEN("the time runs 25 s")
        {
            dev.runFor(25000);

            THEN("in the cycle object 25 is 1 (value of the falling edge)")
            {
                REQUIRE(dev.sentOn(25) == std::vector<unsigned>{1, 1});
                const std::vector<unsigned> times = dev.sentTimesOn(25);
                CAPTURE(times);
                REQUIRE(withinCatalogTolerance(times[0], CatalogCycleMs));
                REQUIRE(withinCatalogTolerance(times[1], 2 * CatalogCycleMs));
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.4 V switch-on and switch-off delay (5 s)
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("V-01 G sends ON after the switch-on delay", "[in16][katalog][v]")
{
    // Source: H p. 30; catalogue 4.4 V-01
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("G rises and stays 8 s")
        {
            dev.setInput('G', true);
            dev.resetClock();
            dev.runFor(8000);

            THEN("object 30 is 1 at 5 s, nothing before")
            {
                REQUIRE(dev.sentOn(30) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 1);
                const unsigned time = dev.sentTimesOn(30)[0];
                CAPTURE(time);
                REQUIRE(withinCatalogTolerance(time, CatalogDelayMs));
            }
        }
    }
}

SCENARIO("V-02 a switch-on delay ends with the falling edge", "[in16][katalog][v]")
{
    // Source: H p. 30, decision F7 (nothing is sent); catalogue 4.4 V-02
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("G rises, falls at 2 s and the time runs 10 s more")
        {
            dev.setInput('G', true);
            dev.resetClock();
            dev.edgeAt('G', false, 2000);
            dev.runFor(10000);

            THEN("nothing is sent on object 30")
            {
                // F sends its cycle on object 25 meanwhile (Z-06)
                REQUIRE(dev.sentOn(30) == std::vector<unsigned>{});
            }
        }
    }
}

SCENARIO("V-03 G sends OFF at once after the switch-on delay", "[in16][katalog][v]")
{
    // Source: H p. 30 ("immer der aktuelle Zustand"); catalogue 4.4 V-03, after V-01
    GIVEN("set A after V-01")
    {
        In16Device dev('A');
        dev.setInput('G', true);
        dev.runFor(8000);
        REQUIRE(dev.sentOn(30) == std::vector<unsigned>{1});
        dev.clearSent();

        WHEN("G falls")
        {
            dev.setInput('G', false);

            THEN("object 30 is 0 at once")
            {
                REQUIRE(dev.sentOn(30) == std::vector<unsigned>{0});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("V-04 H sends OFF after the switch-off delay", "[in16][katalog][v]")
{
    // Source: H p. 30; catalogue 4.4 V-04
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("H rises, falls at 1 s and the time runs 8 s more")
        {
            dev.setInput('H', true);
            dev.resetClock();
            dev.edgeAt('H', false, 1000);
            dev.runFor(8000);

            THEN("object 35 is 1 at once and 0 at 6 s")
            {
                REQUIRE(dev.sentOn(35) == std::vector<unsigned>{1, 0});
                REQUIRE(dev.sentCount() == 2);
                const std::vector<unsigned> times = dev.sentTimesOn(35);
                CAPTURE(times);
                REQUIRE(withinCatalogTolerance(times[0], 0));
                REQUIRE(withinCatalogTolerance(times[1], 1000 + CatalogDelayMs));
            }
        }
    }
}

SCENARIO("V-05 a switch-off delay ends with the next rising edge", "[in16][katalog][v]")
{
    // Source: H p. 30, decision F7 (nothing is sent); catalogue 4.4 V-05
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("H rises, falls at 1 s, rises at 3 s and the time runs 10 s more")
        {
            dev.setInput('H', true);
            dev.resetClock();
            dev.edgeAt('H', false, 1000);
            dev.edgeAt('H', true, 3000);
            dev.runFor(10000);

            THEN("object 35 is 1 at the first rising edge only, no object 35 = 0")
            {
                // F sends its cycle on object 25 meanwhile (Z-06)
                REQUIRE(dev.sentOn(35) == std::vector<unsigned>{1});
            }
        }
    }
}

SCENARIO("V-06 the switch-on delay sends once", "[in16][katalog][v]")
{
    // Source: H p. 30; catalogue 4.4 V-06 (K+0x20 = 00 in the image, F2)
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("G rises and stays 30 s")
        {
            dev.setInput('G', true);
            dev.runFor(30000);

            THEN("exactly one object 30 = 1")
            {
                // F sends its cycle on object 25 meanwhile (Z-06)
                REQUIRE(dev.sentOn(30) == std::vector<unsigned>{1});
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.5 WS send value
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("WS-01 I sends the value 10 on the rising edge", "[in16][katalog][ws]")
{
    // Source: H p. 28; catalogue 4.5 WS-01
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("I rises and falls")
        {
            dev.press('I', CatalogShortHoldMs);

            THEN("object 40 is 10 on the rising edge, nothing else")
            {
                REQUIRE(dev.sentOn(40) == std::vector<unsigned>{10});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("WS-02 J sends the value 100 on the falling edge", "[in16][katalog][ws]")
{
    // Source: H p. 28; catalogue 4.5 WS-02
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("J rises and falls")
        {
            dev.setInput('J', true);
            dev.runFor(100);
            REQUIRE(dev.sentCount() == 0);
            dev.setInput('J', false);

            THEN("object 45 is 100 on the falling edge")
            {
                REQUIRE(dev.sentOn(45) == std::vector<unsigned>{100});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("WS-03 K sends 10 on the rising and 100 on the falling edge", "[in16][katalog][ws]")
{
    // Source: H p. 28; catalogue 4.5 WS-03
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("K rises and falls")
        {
            dev.press('K', CatalogShortHoldMs);

            THEN("object 50 is 10, then 100")
            {
                REQUIRE(dev.sentOn(50) == std::vector<unsigned>{10, 100});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("WS-04 L sends forced positioning ON and not active", "[in16][katalog][ws]")
{
    // Source: H p. 29, table 22; catalogue 4.5 WS-04
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("L rises and falls")
        {
            dev.press('L', CatalogShortHoldMs);

            THEN("object 55 (2 bit) is 3, then 0")
            {
                REQUIRE(dev.sentOn(55) == std::vector<unsigned>{3, 0});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

SCENARIO("WS-05 M sends forced positioning OFF", "[in16][katalog][ws]")
{
    // Source: H p. 29; catalogue 4.5 WS-05
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("M rises")
        {
            dev.setInput('M', true);

            THEN("object 60 (2 bit) is 2")
            {
                REQUIRE(dev.sentOn(60) == std::vector<unsigned>{2});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("WS-06 I sends its value on every rising edge", "[in16][katalog][ws]")
{
    // Source: H p. 28; catalogue 4.5 WS-06
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("I is pressed short twice")
        {
            dev.press('I', CatalogShortHoldMs);
            dev.runFor(300);
            dev.press('I', CatalogShortHoldMs);

            THEN("twice object 40 is 10")
            {
                REQUIRE(dev.sentOn(40) == std::vector<unsigned>{10, 10});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.6 GS grouped switching
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("GS-01 O sends ON on the rising edge on the object of the pair", "[in16][katalog][gs]")
{
    // Source: H p. 21; catalogue 4.6 GS-01
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("O rises and falls")
        {
            dev.press('O', CatalogShortHoldMs);

            THEN("object 70 is 1 on the rising edge, nothing else")
            {
                REQUIRE(dev.sentOn(70) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("GS-02 P sends OFF on the object of the pair", "[in16][katalog][gs]")
{
    // Source: H p. 21, p. 11; catalogue 4.6 GS-02. Object 75 has no group address in set A; no other telegram is sent.
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("P rises")
        {
            dev.setInput('P', true);

            THEN("object 70 is 0, object 75 never")
            {
                REQUIRE(dev.sentOn(70) == std::vector<unsigned>{0});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("GS-03 the pair O/P in set B is turned round", "[in16][katalog][gs]")
{
    // Source: H p. 21 ("umgedreht"); catalogue 4.6 GS-03
    GIVEN("set B")
    {
        In16Device dev('B');

        WHEN("O rises, then P rises")
        {
            dev.setInput('O', true);
            dev.runFor(100);
            dev.setInput('P', true);

            THEN("object 70 is 0, then 1")
            {
                REQUIRE(dev.sentOn(70) == std::vector<unsigned>{0, 1});
                REQUIRE(dev.sentCount() == 2);
            }
        }
    }
}
