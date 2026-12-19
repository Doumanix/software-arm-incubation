/*
 *  catalog_logic.cpp - Scenario catalogue in16, group L (logic), set F
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16_device.h"
#include "catch.hpp"

// Source H: MDT technical manual binary inputs BE, 7/2013 (MDT_THB_Binaereingang_01.pdf), pages as given per scenario.
// Source P: ETS product database MDT_KP_BE_01_Binary_Input_V20a.knxprod, application M-0083_A-0030-20.
// Set F (catalogue 3.2): channels A to G switch ON on the rising edge (objects 0 to 30). Logic 1: AND of A, B, C
// inverted and ext. 1A (object 80), sends on a change of the output (object 82). Logic 2: OR of D and ext. 2B inverted
// (object 84), output inverted, sends on every change of an input (object 85). Logic 3: AND of E, F and ext. 3A
// inverted (object 86, 0 after the start-up, so true), recalls scene 7 (object 88 = 6). Logic 4: OR of G, sends nothing
// by itself (object 91). Catalogue row L-03 is dropped: the ETS hides object 81 while ext. 1B of logic 1 is not active,
// so it never has a group address.

SCENARIO("L-01 logic 1 sends ON once when the last input is true", "[in16][katalog][l]")
{
    // Source: H p. 42-43, example p. 53-55; catalogue 4.12 L-01
    GIVEN("set F, A = B = C = 0 and object 80 = 0")
    {
        In16Device dev('F');

        WHEN("A = 1, B = 1, then object 80 = 1 arrives")
        {
            dev.setInput('A', true);
            dev.setInput('B', true);
            REQUIRE(dev.sentOn(82) == std::vector<unsigned>{});
            dev.receiveObject(80, 1);

            THEN("object 82 is 1 exactly once")
            {
                REQUIRE(dev.sentOn(82) == std::vector<unsigned>{1});
            }
        }
    }
}

SCENARIO("L-02 logic 1 follows its inverted input C", "[in16][katalog][l]")
{
    // Source: H p. 43; catalogue 4.12 L-02, after L-01
    GIVEN("set F after L-01")
    {
        In16Device dev('F');
        dev.setInput('A', true);
        dev.setInput('B', true);
        dev.receiveObject(80, 1);
        REQUIRE(dev.sentOn(82) == std::vector<unsigned>{1});
        dev.clearSent();

        WHEN("C = 1, then C = 0")
        {
            dev.setInput('C', true);
            dev.runFor(100);
            dev.setInput('C', false);

            THEN("object 82 is 0, then 1")
            {
                REQUIRE(dev.sentOn(82) == std::vector<unsigned>{0, 1});
            }
        }
    }
}

SCENARIO("L-04 logic 2 sends on every change of an input", "[in16][katalog][l]")
{
    // Source: H p. 43; catalogue 4.12 L-04
    GIVEN("set F, D = 0 and object 84 = 0")
    {
        In16Device dev('F');

        WHEN("D rises, then falls")
        {
            dev.setInput('D', true);
            dev.runFor(100);
            dev.setInput('D', false);

            THEN("both times object 85 is 0")
            {
                REQUIRE(dev.sentOn(85) == std::vector<unsigned>{0, 0});
            }
        }
    }
}

SCENARIO("L-05 logic 2 follows its inverted external input", "[in16][katalog][l]")
{
    // Source: H p. 42-43; catalogue 4.12 L-05
    GIVEN("set F, D = 0 and object 84 = 0")
    {
        In16Device dev('F');

        WHEN("object 84 = 1 arrives")
        {
            dev.receiveObject(84, 1);

            THEN("object 85 is 1")
            {
                REQUIRE(dev.sentOn(85) == std::vector<unsigned>{1});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("L-06 logic 3 recalls scene 7 once", "[in16][katalog][l]")
{
    // Source: H p. 44; catalogue 4.12 L-06
    GIVEN("set F")
    {
        In16Device dev('F');

        WHEN("E = 1, F = 1")
        {
            dev.setInput('E', true);
            dev.setInput('F', true);

            THEN("object 88 is 6 once")
            {
                REQUIRE(dev.sentOn(88) == std::vector<unsigned>{6});
            }
        }
    }
}

SCENARIO("L-07 logic 3 recalls the scene only when the condition becomes true",
         "[in16][katalog][l]")
{
    // Source: H p. 44, decision F16 (recall only on the change to true); catalogue 4.12 L-07. Object 86 = 0 again
    // from the bus, the same value as after the start-up: the inverted ext. 3A keeps the condition true, a telegram
    // without a change to true.
    GIVEN("set F after L-06")
    {
        In16Device dev('F');
        dev.setInput('E', true);
        dev.setInput('F', true);
        REQUIRE(dev.sentOn(88) == std::vector<unsigned>{6});
        dev.clearSent();

        WHEN("E = 0")
        {
            dev.setInput('E', false);

            THEN("nothing on object 88")
            {
                REQUIRE(dev.sentOn(88) == std::vector<unsigned>{});
            }

            AND_WHEN("E = 1")
            {
                dev.setInput('E', true);
                dev.runFor(1000);

                THEN("object 88 is 6 once")
                {
                    REQUIRE(dev.sentOn(88) == std::vector<unsigned>{6});
                }

                AND_WHEN("object 86 = 0 arrives")
                {
                    dev.clearSent();
                    dev.receiveObject(86, 0);
                    dev.runFor(1000);

                    THEN("nothing on object 88")
                    {
                        REQUIRE(dev.sentOn(88) == std::vector<unsigned>{});
                    }
                }
            }
        }
    }
}

SCENARIO("L-08 logic 4 answers a read request with its output", "[in16][katalog][l]")
{
    // Source: H p. 43, P flag L (read) of object 91; catalogue 4.12 L-08
    GIVEN("set F")
    {
        In16Device dev('F');

        WHEN("G = 1")
        {
            dev.setInput('G', true);

            THEN("nothing on object 91")
            {
                REQUIRE(dev.sentOn(91) == std::vector<unsigned>{});
            }

            AND_WHEN("a read request on object 91 arrives")
            {
                dev.readObject(91);

                THEN("the answer is object 91 = 1")
                {
                    REQUIRE(dev.responsesOn(91) == std::vector<unsigned>{1});
                }
            }
        }
    }
}

SCENARIO("L-09 logic 3 knows the level of an input from the start-up", "[in16][katalog][l]")
{
    // Source: H p. 44, decision F16 (evaluate after the start-up without sending); catalogue 4.12 L-09.
    GIVEN("set F, E = 1 already before the power-up, F = 0")
    {
        PowerUpInputs inputs;
        inputs.highMask = 1u << ('E' - 'A');
        In16Device dev('F', PowerUpTelegrams::Discard, inputs);

        WHEN("F = 1")
        {
            dev.setInput('F', true);

            THEN("object 88 is 6 once")
            {
                REQUIRE(dev.sentOn(88) == std::vector<unsigned>{6});
            }
        }
    }
}

SCENARIO("L-10 logic 3 evaluates its inputs at the start-up without sending", "[in16][katalog][l]")
{
    // Source: H p. 44, decision F16 (evaluate after the start-up without sending, recall only on the change to true);
    // catalogue 4.12 L-10. The power-up telegrams stay observable.
    GIVEN("set F, E = F = 1 already before the power-up")
    {
        PowerUpInputs inputs;
        inputs.highMask = (1u << ('E' - 'A')) | (1u << ('F' - 'A'));
        In16Device dev('F', PowerUpTelegrams::Keep, inputs);
        dev.runFor(1000);

        THEN("nothing on object 88 at the start-up")
        {
            REQUIRE(dev.sentOn(88) == std::vector<unsigned>{});
        }

        WHEN("E = 0")
        {
            dev.clearSent();
            dev.setInput('E', false);

            THEN("nothing on object 88")
            {
                REQUIRE(dev.sentOn(88) == std::vector<unsigned>{});
            }

            AND_WHEN("E = 1")
            {
                dev.setInput('E', true);
                dev.runFor(1000);

                THEN("object 88 is 6 once")
                {
                    REQUIRE(dev.sentOn(88) == std::vector<unsigned>{6});
                }
            }
        }
    }
}

SCENARIO("L-11 logic 4 answers a read request with the value from the start-up", "[in16][katalog][l]")
{
    // Source: H p. 43, decision F16 (evaluate after the start-up without sending: the value of the output object is
    // set, nothing is sent); catalogue 4.12 L-11. The power-up telegrams stay observable.
    GIVEN("set F, G = 1 already before the power-up")
    {
        PowerUpInputs inputs;
        inputs.highMask = 1u << ('G' - 'A');
        In16Device dev('F', PowerUpTelegrams::Keep, inputs);
        dev.runFor(1000);

        THEN("nothing on object 91 at the start-up")
        {
            REQUIRE(dev.sentOn(91) == std::vector<unsigned>{});
        }

        WHEN("a read request on object 91 arrives")
        {
            dev.readObject(91);

            THEN("the answer is object 91 = 1")
            {
                REQUIRE(dev.responsesOn(91) == std::vector<unsigned>{1});
            }
        }
    }
}

SCENARIO("L-12 logic 1 sends on a change of its output after the start-up", "[in16][katalog][l]")
{
    // Source: H p. 42-43, decision F16 (evaluate after the start-up without sending: the output stays 0 with object
    // 80 = 0, logic 1 knows A and B from the start-up); catalogue 4.12 L-12. The power-up telegrams stay observable.
    GIVEN("set F, A = B = 1 already before the power-up, C = 0")
    {
        PowerUpInputs inputs;
        inputs.highMask = (1u << ('A' - 'A')) | (1u << ('B' - 'A'));
        In16Device dev('F', PowerUpTelegrams::Keep, inputs);
        dev.runFor(1000);

        THEN("nothing on object 82 at the start-up")
        {
            REQUIRE(dev.sentOn(82) == std::vector<unsigned>{});
        }

        WHEN("object 80 = 0 arrives")
        {
            dev.clearSent();
            dev.receiveObject(80, 0);

            THEN("nothing on object 82")
            {
                REQUIRE(dev.sentOn(82) == std::vector<unsigned>{});
            }

            AND_WHEN("object 80 = 1 arrives")
            {
                dev.receiveObject(80, 1);

                THEN("object 82 is 1 once")
                {
                    REQUIRE(dev.sentOn(82) == std::vector<unsigned>{1});
                }

                AND_WHEN("object 80 = 1 arrives again")
                {
                    dev.clearSent();
                    dev.receiveObject(80, 1);

                    THEN("nothing on object 82")
                    {
                        REQUIRE(dev.sentOn(82) == std::vector<unsigned>{});
                    }
                }
            }
        }
    }
}
