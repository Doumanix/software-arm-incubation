/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <cstring>
#include <vector>

#include <sblib/ioports.h>

#include <ARMPinItem.h>

#include <catch.hpp>

namespace
{

constexpr int pinCount = sizeof(ARMPinItem::PortPins) / sizeof(ARMPinItem::PortPins[0]);

#ifdef MSA_USER_EEPROM_SPI

bool ssp1Pin(const int pin)
{
    return (pin == PIO3_2) || (pin == PIO2_2) || (pin == PIO2_3) || (pin == PIO2_4);
}

/** The emulated registers an ARM pin can change: GPIO, IOCON, the timers of the PWM and the NVIC. */
std::vector<uint8_t> registers()
{
    std::vector<uint8_t> bytes;
    const auto add = [&bytes](const void* reg, const size_t size)
    {
        const auto* first = static_cast<const uint8_t*>(reg);
        bytes.insert(bytes.end(), first, first + size);
    };
    for (const LPC_GPIO_TypeDef* g : std::initializer_list<const LPC_GPIO_TypeDef*>{LPC_GPIO0, LPC_GPIO1, LPC_GPIO2, LPC_GPIO3})
    {
        add(g, sizeof(*g));
    }
    for (const LPC_TMR_TypeDef* t : {LPC_TMR16B0, LPC_TMR16B1, LPC_TMR32B0, LPC_TMR32B1})
    {
        add(t, sizeof(*t));
    }
    add(LPC_IOCON, sizeof(*LPC_IOCON));
    add(NVIC, sizeof(*NVIC));
    return bytes;
}

int portNumber(const int pin)
{
    for (int i = 0; i < pinCount; i++)
    {
        if (ARMPinItem::PortPins[i] == pin)
        {
            return i;
        }
    }
    return -1;
}

#endif

} // namespace

#ifdef MSA_USER_EEPROM_SPI

TEST_CASE("ARM pins: SSP1 of the user EEPROM is reserved", "[ARMPinItem]")
{
    for (int i = 0; i < pinCount; i++)
    {
        INFO("pin index " << i);
        REQUIRE(ARMPinItem::Reserved(ARMPinItem::PortPins[i]) == ssp1Pin(ARMPinItem::PortPins[i]));
    }
}

TEST_CASE("ARM pins: a reserved pin keeps its com objects but is neither set up nor switched", "[ARMPinItem]")
{
    for (const int pin : {PIO3_2, PIO2_2, PIO2_3, PIO2_4})
    {
        for (const ARMPinType type : {ARMPinType::InputPullup, ARMPinType::Output, ARMPinType::PWM,
                                      ARMPinType::DHT22})
        {
            INFO("pin index " << portNumber(pin) << ", type " << static_cast<int>(type));
            REQUIRE(portNumber(pin) >= 0);
            ARMPinConfig config {};
            config.BaseConfig.Type = type;
            uint16_t objRamPointer = 0x5FC;
            const std::vector<uint8_t> before = registers();

            ARMPinItem item(1, static_cast<uint8_t>(portNumber(pin)), &config, nullptr, objRamPointer);
            REQUIRE(registers() == before);
            REQUIRE(item.ComObjCount() == 4);
            item.Loop(1000, 1);
            item.Loop(1001, 0);
            REQUIRE(registers() == before);
            REQUIRE(objRamPointer == 0x5FC); // no com object got a value address
        }
    }
}

#else

TEST_CASE("ARM pins: with the user EEPROM in the flash no pin is reserved", "[ARMPinItem]")
{
    for (int i = 0; i < pinCount; i++)
    {
        INFO("pin index " << i);
        REQUIRE_FALSE(ARMPinItem::Reserved(ARMPinItem::PortPins[i]));
    }
}

#endif
