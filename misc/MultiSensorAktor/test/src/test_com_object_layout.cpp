/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <HelperFunctions.h>
#include <sblib/eib/types.h>

#include <catch.hpp>

namespace
{

/// Reads an entry through the interface of the sblib, as ComObjectsBCU2 does
bool lookup(ComObjectLayout& layout, const int objno, uint8_t& type, uint16_t& valueAddress)
{
    return layout.object(objno, type, valueAddress);
}

} // namespace

TEST_CASE("An empty layout knows no object and no flags table", "[MsaComObjectLayout]")
{
    MsaComObjectLayout layout;
    uint8_t type = 0x55;
    uint16_t valueAddress = 0x5555;

    REQUIRE_FALSE(lookup(layout, 0, type, valueAddress));
    REQUIRE_FALSE(lookup(layout, 1, type, valueAddress));
    REQUIRE_FALSE(lookup(layout, -1, type, valueAddress));
    REQUIRE_FALSE(lookup(layout, 255, type, valueAddress));
    // the outputs stay untouched, ComObjectsBCU2 then reads the com object table
    REQUIRE(type == 0x55);
    REQUIRE(valueAddress == 0x5555);
    REQUIRE(layout.flagsTableAddress() == 0);
}

TEST_CASE("A set object returns its type and value address", "[MsaComObjectLayout]")
{
    MsaComObjectLayout layout;
    layout.setObject(1, BYTE_2, 0x5FC);

    uint8_t type = 0;
    uint16_t valueAddress = 0;
    REQUIRE(lookup(layout, 1, type, valueAddress));
    REQUIRE(type == BYTE_2);
    REQUIRE(valueAddress == 0x5FC);
}

TEST_CASE("Objects the application didn't set stay unknown", "[MsaComObjectLayout]")
{
    MsaComObjectLayout layout;
    layout.setObject(5, BIT_1, 0x600);

    uint8_t type = 0;
    uint16_t valueAddress = 0;
    for (int objno = 0; objno < 5; objno++)
    {
        CAPTURE(objno);
        REQUIRE_FALSE(lookup(layout, objno, type, valueAddress));
    }
    // behind the highest object, within the grown capacity and beyond it
    REQUIRE_FALSE(lookup(layout, 6, type, valueAddress));
    REQUIRE_FALSE(lookup(layout, 21, type, valueAddress));
    REQUIRE_FALSE(lookup(layout, 1000, type, valueAddress));
}

TEST_CASE("Type 0 (BIT_1) and address 0 are valid entries", "[MsaComObjectLayout]")
{
    MsaComObjectLayout layout;
    layout.setObject(0, BIT_1, 0);

    uint8_t type = 0xAA;
    uint16_t valueAddress = 0xAAAA;
    REQUIRE(lookup(layout, 0, type, valueAddress));
    REQUIRE(type == BIT_1);
    REQUIRE(valueAddress == 0);
}

TEST_CASE("Growing keeps the objects set before", "[MsaComObjectLayout]")
{
    MsaComObjectLayout layout;
    layout.setObject(1, BIT_1, 0x5FC);
    layout.setObject(2, BYTE_1, 0x5FD);
    layout.setObject(40, BYTE_4, 0x5FE); // beyond the first capacity of 1 + 16 entries (object 2 still fits)
    layout.setObject(255, MAXDATA, 0x700); // the object counter of the product data goes up to 255

    uint8_t type = 0;
    uint16_t valueAddress = 0;
    REQUIRE(lookup(layout, 1, type, valueAddress));
    REQUIRE(type == BIT_1);
    REQUIRE(valueAddress == 0x5FC);
    REQUIRE(lookup(layout, 2, type, valueAddress));
    REQUIRE(type == BYTE_1);
    REQUIRE(valueAddress == 0x5FD);
    REQUIRE(lookup(layout, 40, type, valueAddress));
    REQUIRE(type == BYTE_4);
    REQUIRE(valueAddress == 0x5FE);
    REQUIRE(lookup(layout, 255, type, valueAddress));
    REQUIRE(type == MAXDATA);
    REQUIRE(valueAddress == 0x700);
    REQUIRE_FALSE(lookup(layout, 3, type, valueAddress));
    REQUIRE_FALSE(lookup(layout, 41, type, valueAddress));
}

TEST_CASE("Objects set in descending order", "[MsaComObjectLayout]")
{
    MsaComObjectLayout layout;
    for (int objno = 30; objno >= 0; objno--)
    {
        layout.setObject(objno, BYTE_1, static_cast<uint16_t>(0x5FC + objno));
    }

    for (int objno = 0; objno <= 30; objno++)
    {
        CAPTURE(objno);
        uint8_t type = 0;
        uint16_t valueAddress = 0;
        REQUIRE(lookup(layout, objno, type, valueAddress));
        REQUIRE(type == BYTE_1);
        REQUIRE(valueAddress == 0x5FC + objno);
    }
}

TEST_CASE("Setting an object again replaces it", "[MsaComObjectLayout]")
{
    MsaComObjectLayout layout;
    layout.setObject(3, BIT_1, 0x600);
    layout.setObject(3, BYTE_2, 0x610);

    uint8_t type = 0;
    uint16_t valueAddress = 0;
    REQUIRE(lookup(layout, 3, type, valueAddress));
    REQUIRE(type == BYTE_2);
    REQUIRE(valueAddress == 0x610);
}

TEST_CASE("A negative object number is ignored", "[MsaComObjectLayout]")
{
    MsaComObjectLayout layout;
    layout.setObject(-1, BYTE_1, 0x600);

    uint8_t type = 0;
    uint16_t valueAddress = 0;
    REQUIRE_FALSE(lookup(layout, -1, type, valueAddress));
    REQUIRE_FALSE(lookup(layout, 0, type, valueAddress));
}

TEST_CASE("The flags table address is the one set", "[MsaComObjectLayout]")
{
    MsaComObjectLayout layout;
    layout.setFlagsTable(0x6C5); // as setup() of the MSA
    REQUIRE(layout.flagsTableAddress() == 0x6C5);
}
