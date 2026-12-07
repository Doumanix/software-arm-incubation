/*
 *  bus_voltage_return.cpp - Contacts and logic after bus voltage return
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "out8.h"
#include "out8_scenario.h"
#include "catch.hpp"

namespace
{
    constexpr unsigned OpenerToClose = 1;
    constexpr unsigned OpenerToOpen = 2;
    constexpr unsigned Output = 1;
    constexpr unsigned LogicObject = 1; //!< additional function 1
} // namespace

TEST_CASE_METHOD(Out8TestFixture, "OUT8 - Opener after bus voltage return", "[POWER]")
{
    // "Verhalten nach Busspannungswiederkehr" names the state of the contact, "Kontakt schließen" or "Kontakt öffnen"
    // (p. 298), and the function diagrams put the reaction behind the relay operation (pp. 295, 296). So the value
    // sets the contact itself, for a normally closed output (Öffner) as for a closer.
    Out8Scenario device;
    device.start(Out8Parameters()
                         .opener(OpenerToClose)
                         .afterBusVoltageReturn(OpenerToClose, BusVoltageReturn::CloseContact)
                         .opener(OpenerToOpen)
                         .afterBusVoltageReturn(OpenerToOpen, BusVoltageReturn::OpenContact));

    REQUIRE(device.contactClosed(OpenerToClose));
    REQUIRE_FALSE(device.contactClosed(OpenerToOpen));
}

TEST_CASE_METHOD(Out8TestFixture, "OUT8 - Logic after bus voltage return", "[POWER][LOGIC]")
{
    // Own reading, the manual leaves it open (p. 298): after bus voltage return the outputs are switched to their
    // start-up state without time function and logic, and the output of the time function takes over that state.
    // So the contact closed by "Kontakt schließen" counts as an output of the time function that is on, and OR with
    // logic object 0 keeps the contact closed.
    Out8Scenario device;
    device.start(Out8Parameters()
                         .afterBusVoltageReturn(Output, BusVoltageReturn::CloseContact)
                         .additionalFunction(LogicObject, Output, AdditionalFunction::Logic, LogicFunction::Or));
    REQUIRE(device.contactClosed(Output));

    device.receiveAdditional(LogicObject, 0);
    REQUIRE(device.contactClosed(Output));
}
