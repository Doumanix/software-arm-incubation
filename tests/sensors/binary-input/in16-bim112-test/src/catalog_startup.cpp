/*
 *  catalog_startup.cpp - Scenario catalogue in16, groups W (start-up, bus voltage return) and R (telegram rate), sets A,
 *  C and G
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in16_device.h"
#include "catch.hpp"

// Source H: MDT technical manual binary inputs BE, 7/2013 (MDT_THB_Binaereingang_01.pdf), pages as given per scenario.
// Source P: ETS product database MDT_KP_BE_01_Binary_Input_V20a.knxprod, application M-0083_A-0030-20.
// Set G (catalogue 3.2): device start-up time 5 s, query the values for toggling and the external logic objects
// (0x48DD = 03); A toggle rising (object 1), B short/long toggle (objects 6, 8), C one-button dimming (object 12), D
// one-button blind (object 17), E send state with bus return (object 20), F send state without (object 25), G value
// 10/100 with bus return (object 30), H send state 0/1 cyclic every 10 s (object 35), I switch rising (object 40),
// logic 1 with ext. 1A (object 80). The power-up telegrams stay observable; the clock starts at the begin of the
// power-up. Decision F17: the start-up time applies to every start, edges in it are dropped, the bus return actions use
// the state at its end, the cycle starts at its end.

namespace
{
    /** Bit of channel c in PowerUpInputs::highMask. */
    constexpr unsigned channelBit(char channel)
    {
        return 1u << (channel - 'A');
    }

    /** Flags of the external logic objects as the ETS writes them (P O-80): C, W, T, priority low; R = 0, U = 0. */
    constexpr uint8_t ObjectFlagsEts = 0x57;
} // namespace

SCENARIO("W-01 nothing is sent during the device start-up time", "[in16][katalog][w]")
{
    // Source: H p. 14 (device start-up time), decision F17; catalogue 4.14 W-01
    GIVEN("set G")
    {
        WHEN("the device starts")
        {
            In16Device dev('G', PowerUpTelegrams::Keep);

            THEN("no telegram and no read request before 5 s")
            {
                const std::vector<unsigned> times = dev.sentTimes();
                CAPTURE(times);
                REQUIRE(!times.empty());
                for (const unsigned time : times)
                {
                    REQUIRE((time >= CatalogStartupSetGMs || withinCatalogTolerance(time, CatalogStartupSetGMs)));
                }
            }
        }
    }
}

SCENARIO("W-02 the values for toggling are queried after the start-up time", "[in16][katalog][w]")
{
    // Source: H p. 15; catalogue 4.14 W-02
    GIVEN("set G")
    {
        WHEN("the device starts")
        {
            In16Device dev('G', PowerUpTelegrams::Keep);

            THEN("after 5 s read requests on the objects 1, 6, 8 and 12")
            {
                REQUIRE(dev.readRequestsOn(1) == 1);
                REQUIRE(dev.readRequestsOn(6) == 1);
                REQUIRE(dev.readRequestsOn(8) == 1);
                REQUIRE(dev.readRequestsOn(12) == 1);
                REQUIRE(withinCatalogTolerance(dev.sentTimes()[0], CatalogStartupSetGMs));
            }
        }
    }
}

SCENARIO("W-03 the value for change of direction is queried as well", "[in16][katalog][w]")
{
    // Source: H p. 15, decision F8 (query: yes); catalogue 4.14 W-03
    GIVEN("set G")
    {
        WHEN("the device starts")
        {
            In16Device dev('G', PowerUpTelegrams::Keep);

            THEN("a read request on object 17")
            {
                REQUIRE(dev.readRequestsOn(17) == 1);
            }
        }
    }
}

SCENARIO("W-04 the answer to the query is the value for toggling", "[in16][katalog][w]")
{
    // Source: H p. 15; catalogue 4.14 W-04. The answer arrives as group response on object 1, which needs its update
    // flag (sblib com_objectsBCU1.cpp:140-150).
    GIVEN("set G and the answer object 1 = 1")
    {
        In16Device dev('G');
        dev.receiveObjectResponse(1, 1);

        WHEN("A rises after the start")
        {
            dev.setInput('A', true);

            THEN("object 0 is 0")
            {
                REQUIRE(dev.sentOn(0) == std::vector<unsigned>{0});
                REQUIRE(dev.sentCount() == 1);
            }
        }
    }
}

SCENARIO("W-05 without the query nothing is queried", "[in16][katalog][w]")
{
    // Source: H p. 15; catalogue 4.14 W-05
    GIVEN("set A (query off)")
    {
        WHEN("the device starts, then C rises")
        {
            In16Device dev('A', PowerUpTelegrams::Keep);
            dev.runUntil(CatalogStartupMs + 100);
            dev.setInput('C', true);

            THEN("no read request, object 10 is 1")
            {
                REQUIRE(dev.readRequests() == 0);
                REQUIRE(dev.sentOn(10) == std::vector<unsigned>{1});
            }
        }
    }
}

SCENARIO("W-06 E sends its state after the start-up time", "[in16][katalog][w]")
{
    // Source: H p. 26; catalogue 4.14 W-06
    GIVEN("set G")
    {
        WHEN("the device starts with E = 1")
        {
            PowerUpInputs inputs;
            inputs.highMask = channelBit('E');
            In16Device dev('G', PowerUpTelegrams::Keep, inputs);

            THEN("after 5 s object 20 is 1")
            {
                REQUIRE(dev.sentOn(20) == std::vector<unsigned>{1});
                REQUIRE(withinCatalogTolerance(dev.sentTimesOn(20)[0], CatalogStartupSetGMs));
            }
        }

        WHEN("the device starts with E = 0")
        {
            In16Device dev('G', PowerUpTelegrams::Keep);

            THEN("after 5 s object 20 is 0")
            {
                REQUIRE(dev.sentOn(20) == std::vector<unsigned>{0});
                REQUIRE(withinCatalogTolerance(dev.sentTimesOn(20)[0], CatalogStartupSetGMs));
            }
        }
    }
}

SCENARIO("W-07 F without bus return action sends nothing", "[in16][katalog][w]")
{
    // Source: H p. 26 ("nichts senden"); catalogue 4.14 W-07
    GIVEN("set G, F = 1")
    {
        PowerUpInputs inputs;
        inputs.highMask = channelBit('F');

        WHEN("the device starts and 30 s pass")
        {
            In16Device dev('G', PowerUpTelegrams::Keep, inputs);
            dev.runUntil(30000);

            THEN("no telegram on object 25")
            {
                REQUIRE(dev.sentOn(25) == std::vector<unsigned>{});
            }
        }
    }
}

SCENARIO("W-08 G sends its value after the start-up time", "[in16][katalog][w]")
{
    // Source: P d_behaviourBusPowerUp_Value; catalogue 4.14 W-08
    GIVEN("set G")
    {
        WHEN("the device starts with G = 1")
        {
            PowerUpInputs inputs;
            inputs.highMask = channelBit('G');
            In16Device dev('G', PowerUpTelegrams::Keep, inputs);

            THEN("object 30 is 10")
            {
                REQUIRE(dev.sentOn(30) == std::vector<unsigned>{10});
            }
        }

        WHEN("the device starts with G = 0")
        {
            In16Device dev('G', PowerUpTelegrams::Keep);

            THEN("object 30 is 100")
            {
                REQUIRE(dev.sentOn(30) == std::vector<unsigned>{100});
            }
        }
    }
}

SCENARIO("W-09 H sends nothing at the start, then in its cycle", "[in16][katalog][w]")
{
    // Source: H p. 26-27, decisions F4 and F17 (cycle from the end of the start-up time); catalogue 4.14 W-09
    GIVEN("set G, H = 0")
    {
        WHEN("the device starts and 25 s pass")
        {
            In16Device dev('G', PowerUpTelegrams::Keep);
            dev.runUntil(25000 + 25000 * CatalogTolerancePercent / 100);

            THEN("object 35 is 1 at 15 and 25 s, nothing at the start")
            {
                REQUIRE(dev.sentOn(35) == std::vector<unsigned>{1, 1});
                const std::vector<unsigned> times = dev.sentTimesOn(35);
                CAPTURE(times);
                REQUIRE(withinCatalogTolerance(times[0], CatalogStartupSetGMs + CatalogCycleMs));
                REQUIRE(withinCatalogTolerance(times[1], CatalogStartupSetGMs + 2 * CatalogCycleMs));
            }
        }
    }
}

SCENARIO("W-10 an edge during the start-up time is dropped", "[in16][katalog][w]")
{
    // Source: decision F17 (edges in the start-up time are dropped, bus return actions with the state at its end; I
    // has none); catalogue 4.14 W-10
    GIVEN("set G, I = 0")
    {
        PowerUpInputs inputs;
        inputs.changeChannel = 'I';
        inputs.changeAtMs = 2000;

        WHEN("I = 1 at 2 s after the begin of the start, then 10 s pass")
        {
            In16Device dev('G', PowerUpTelegrams::Keep, inputs);
            dev.runUntil(12000);

            THEN("nothing on object 40")
            {
                REQUIRE(dev.sentOn(40) == std::vector<unsigned>{});
            }
        }
    }
}

SCENARIO("W-11 the external logic object is queried", "[in16][katalog][w]")
{
    // Source: H p. 41; catalogue 4.14 W-11
    GIVEN("set G")
    {
        WHEN("the device starts")
        {
            In16Device dev('G', PowerUpTelegrams::Keep);

            THEN("a read request on object 80")
            {
                REQUIRE(dev.readRequestsOn(80) == 1);
            }
        }
    }
}

SCENARIO("W-12 the cycle bits of the dimmer F do not query", "[in16][katalog][w]")
{
    // Source: H p. 15, P 0x48DD; catalogue 4.14 W-12
    GIVEN("set C (query off), F with K+0x20 = 03")
    {
        WHEN("the device starts and 10 s pass")
        {
            In16Device dev('C', PowerUpTelegrams::Keep);
            dev.runUntil(10000);

            THEN("no read request, also not on object 27")
            {
                REQUIRE(dev.readRequestsOn(27) == 0);
                REQUIRE(dev.readRequests() == 0);
            }
        }
    }
}

SCENARIO("W-13 without the update flag the answer for the logic object is dropped", "[in16][katalog][w]")
{
    // Source: KNX semantics of the update flag, a group response only updates an object with U = 1 (sblib
    // com_objectsBCU1.cpp:146-150); P object 80 UpdateFlag="Disabled"; catalogue 4.14 W-13
    GIVEN("set G, object 80 with the flags of the ETS (0x57, U = 0)")
    {
        const EepromImage image = loadSetImage('G');
        REQUIRE(image.bytes[objectConfigAddress(image, 80) - image.startAddress] == ObjectFlagsEts);

        WHEN("the device starts and queries object 80, then the response object 80 = 1 arrives")
        {
            In16Device dev(image, PowerUpTelegrams::Keep);
            REQUIRE(dev.readRequestsOn(80) == 1);
            dev.receiveObjectResponse(80, 1);

            THEN("object 80 stays 0")
            {
                REQUIRE(dev.objectValue(80) == 0);
            }
        }
    }
}

SCENARIO("W-14 with the update flag the answer for the logic object is taken", "[in16][katalog][w]")
{
    // Source: as W-13, the flags are only changed in the image of this test, not in the ETS; catalogue 4.14 W-14
    GIVEN("set G, object 80 with U = 1 (0xd7)")
    {
        EepromImage image = loadSetImage('G');
        const unsigned config = objectConfigAddress(image, 80) - image.startAddress;
        REQUIRE(image.bytes[config] == ObjectFlagsEts);
        image.bytes[config] = ObjectFlagsEts | COMCONF_UPDATE;

        WHEN("the device starts and queries object 80, then the response object 80 = 1 arrives")
        {
            In16Device dev(image, PowerUpTelegrams::Keep);
            REQUIRE(dev.readRequestsOn(80) == 1);
            dev.receiveObjectResponse(80, 1);

            THEN("object 80 is 1")
            {
                REQUIRE(dev.objectValue(80) == 1);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4.15 R telegram rate limit (R-01 is dropped in the catalogue)
// ---------------------------------------------------------------------------------------------------------------------

SCENARIO("R-02 without the limitation of telegrams every edge is sent", "[in16][katalog][r]")
{
    // Source: P "Limitation of telegrams" inactive (0x48D4 = 00); catalogue 4.15 R-02
    GIVEN("set A")
    {
        In16Device dev('A');

        WHEN("E has 40 edges 200 ms apart")
        {
            dev.resetClock();
            for (unsigned i = 0; i < 40; i++)
            {
                dev.edgeAt('E', (i % 2) == 0, 100 + 200 * i);
            }
            dev.runFor(100);

            THEN("40 telegrams on object 20")
            {
                REQUIRE(dev.sentOn(20).size() == 40);
            }
        }
    }
}
