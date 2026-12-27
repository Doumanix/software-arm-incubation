/*
 *  in4_device.cpp - The in4-bcu2 application on the host: input pins in, group telegrams out
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in4_device.h"
#include "app_in4.h"
#include "com_objs.h"
#include "config.h"
#include "params.h"
#include <sblib/digital_pin.h>
#include <sblib/eib/propertiesBCU2.h>
#include <sblib/eib/types.h>
#include "catch.hpp"

namespace
{
    // User EEPROM of the BCU2 (UserEepromBCU2, sblib/inc/sblib/eib/userEepromBCU2.h): 0x100..0x4ff
    constexpr uint32_t USER_EEPROM_START = 0x100;
    constexpr uint32_t USER_EEPROM_SIZE = 0x400;
    constexpr uint32_t LOAD_STATES = 0x470;       //!< load state of interface object i at 0x470 + i
    constexpr uint32_t ADDR_TAB_POINTER = 0x478;  //!< address of the address table, low byte first
    constexpr uint32_t ASSOC_TAB_POINTER = 0x47A; //!< address of the association table, low byte first
    constexpr uint32_t COMMS_TAB_POINTER = 0x47C; //!< address of the object table, low byte first

    // Tables of the test, behind the parameters of the application (up to 0x1ff)
    constexpr uint32_t ADDR_TABLE = 0x200;   //!< number of entries incl. the own address, then 2 bytes each
    constexpr uint32_t ASSOC_TABLE = 0x240;  //!< number of entries, then pairs (address index, object)
    constexpr uint32_t OBJECT_TABLE = 0x280; //!< number of objects, RAM flags pointer, then 4 bytes per object
    constexpr uint32_t TABLE_COUNT_SIZE = 1;
    constexpr uint32_t TABLE_ENTRY_SIZE = 2;
    constexpr uint32_t OBJECT_TABLE_HEADER_SIZE = 3; //!< number of objects and pointer to the RAM flags
    constexpr uint32_t OBJECT_ENTRY_SIZE = 4;        //!< data pointer (high byte first), config, type
    constexpr uint32_t OBJECT_CONFIG_OFFSET = 2;
    constexpr uint32_t OBJECT_TYPE_OFFSET = 3;
    constexpr uint8_t OBJECT_CONFIG = COMCONF_COMM | COMCONF_READ | COMCONF_WRITE | COMCONF_TRANS;

    // User RAM of the BCU2 (0x00..0xff), outside the system status at 0x60
    constexpr uint16_t OBJECT_VALUES = 0x70; //!< one byte per object
    constexpr uint16_t FLAGS_TABLE = 0x90;   //!< 4 bits per object

    // Every object number the application uses: primary, secondary and lock object of each input (com_objs.h)
    constexpr uint32_t OBJECT_COUNT = COMOBJ_LOCK1 + NUM_CHANNELS;
    constexpr uint32_t ADDRESS_COUNT = 1 + OBJECT_COUNT; //!< the own address and one group address per object
    constexpr uint16_t OWN_ADDRESS = 0x1101;             //!< 1.1.1
    constexpr unsigned GROUP_MAIN = 1;                   //!< object k has the group address 1/0/(k + 1)
    constexpr unsigned GROUP_MIDDLE = 0;

    static_assert(ADDR_TABLE + TABLE_COUNT_SIZE + TABLE_ENTRY_SIZE * ADDRESS_COUNT <= ASSOC_TABLE,
                  "address table overlaps");
    static_assert(ASSOC_TABLE + TABLE_COUNT_SIZE + TABLE_ENTRY_SIZE * OBJECT_COUNT <= OBJECT_TABLE,
                  "association table overlaps");
    static_assert(OBJECT_TABLE + OBJECT_TABLE_HEADER_SIZE + OBJECT_ENTRY_SIZE * OBJECT_COUNT <= LOAD_STATES,
                  "object table overlaps");
    static_assert(OBJECT_VALUES + OBJECT_COUNT <= FLAGS_TABLE, "object values overlap");

    // Parameters of the application (params.h and their use in app_in4.cpp, app_main.cpp)
    constexpr uint32_t TYPE_BITS = 4;              //!< EE_INPUT1_TYPE: 4 bits per input, two inputs per byte
    constexpr uint32_t INPUTS_PER_TYPE_BYTE = 2;   //!< odd input (1, 3) in the low half, even input in the high half
    constexpr uint32_t CHANNEL_PARAMS_SIZE = 4;    //!< EE_CHANNEL_PARAMS_BASE: 4 bytes per input
    constexpr uint32_t SWITCH_COMMANDS_OFFSET = 2; //!< params[2] of switchChannelChanged()
    constexpr uint32_t FALLING_PRIMARY_Pos = 0;    //!< command of the falling edge on the primary object
    constexpr uint32_t RISING_PRIMARY_Pos = 2;     //!< command of the rising edge on the primary object
    constexpr uint8_t SWITCH_COMMANDS = (CMD_ON << RISING_PRIMARY_Pos) | (CMD_OFF << FALLING_PRIMARY_Pos);
    constexpr uint8_t DEBOUNCE_FACTOR = 10; //!< EE_INPUT_DEBOUNCE_TIME in 0.5 ms, 5 ms
    constexpr uint32_t HALF_MS_PER_MS = 2;
    constexpr uint32_t DEBOUNCE_MS = DEBOUNCE_FACTOR / HALF_MS_PER_MS;

    // bcu.begin(2, 0x9009, 0x01) in setup() of the application (app_main.cpp)
    constexpr int MANUFACTURER_ID = 2;
    constexpr int DEVICE_TYPE = 0x9009;
    constexpr int APPLICATION_VERSION = 1;

    // The application keeps the default programming pin of the library, PIN_PROG = PIO2_0 on the LPC11xx
    // (gpio_lpc11xx.h), which is also the pin of input 4 (config.h). The library drives it as LED in every BCU loop,
    // so input 4 would follow the LED. BcuBase::progPin 0: the library does not handle the programming pin.
    constexpr int NO_PROGRAMMING_PIN = 0;

    uint8_t& at(std::vector<uint8_t>& image, uint32_t address)
    {
        return image[address - USER_EEPROM_START];
    }

    void write16LowFirst(std::vector<uint8_t>& image, uint32_t address, uint16_t value)
    {
        at(image, address) = lowOctet(value);
        at(image, address + 1) = highOctet(value);
    }

    void write16HighFirst(std::vector<uint8_t>& image, uint32_t address, uint16_t value)
    {
        at(image, address) = highOctet(value);
        at(image, address + 1) = lowOctet(value);
    }

    void requireValidInput(uint32_t input)
    {
        REQUIRE(input >= 1);
        REQUIRE(input <= NUM_CHANNELS);
    }

    std::vector<uint8_t> eepromImage(const std::vector<uint8_t>& types)
    {
        REQUIRE(types.size() == NUM_CHANNELS);
        std::vector<uint8_t> image(USER_EEPROM_SIZE, 0);

        at(image, LOAD_STATES + OT_ADDR_TABLE) = LS_LOADED;
        at(image, LOAD_STATES + OT_ASSOC_TABLE) = LS_LOADED;
        at(image, LOAD_STATES + OT_APPLICATION) = LS_LOADED;
        write16LowFirst(image, ADDR_TAB_POINTER, ADDR_TABLE);
        write16LowFirst(image, ASSOC_TAB_POINTER, ASSOC_TABLE);
        write16LowFirst(image, COMMS_TAB_POINTER, OBJECT_TABLE);

        at(image, ADDR_TABLE) = ADDRESS_COUNT;
        write16HighFirst(image, ADDR_TABLE + TABLE_COUNT_SIZE, OWN_ADDRESS);
        at(image, ASSOC_TABLE) = OBJECT_COUNT;
        at(image, OBJECT_TABLE) = OBJECT_COUNT;
        write16HighFirst(image, OBJECT_TABLE + TABLE_COUNT_SIZE, FLAGS_TABLE);
        for (uint32_t object = 0; object < OBJECT_COUNT; object++)
        {
            const uint32_t addressIndex = object + 1; // index 0 is the own address
            write16HighFirst(image, ADDR_TABLE + TABLE_COUNT_SIZE + TABLE_ENTRY_SIZE * addressIndex,
                             objectAddress(object));
            const uint32_t association = ASSOC_TABLE + TABLE_COUNT_SIZE + TABLE_ENTRY_SIZE * object;
            at(image, association) = static_cast<uint8_t>(addressIndex);
            at(image, association + 1) = static_cast<uint8_t>(object);
            const uint32_t entry = OBJECT_TABLE + OBJECT_TABLE_HEADER_SIZE + OBJECT_ENTRY_SIZE * object;
            write16HighFirst(image, entry, static_cast<uint16_t>(OBJECT_VALUES + object));
            at(image, entry + OBJECT_CONFIG_OFFSET) = OBJECT_CONFIG;
            at(image, entry + OBJECT_TYPE_OFFSET) = BIT_1;
        }

        at(image, EE_INPUT_DEBOUNCE_TIME) = DEBOUNCE_FACTOR;
        for (uint32_t channel = 0; channel < NUM_CHANNELS; channel++)
        {
            const uint32_t shift = TYPE_BITS * (channel % INPUTS_PER_TYPE_BYTE);
            at(image, EE_INPUT1_TYPE + channel / INPUTS_PER_TYPE_BYTE) |= static_cast<uint8_t>(types[channel] << shift);
            at(image, EE_CHANNEL_PARAMS_BASE + CHANNEL_PARAMS_SIZE * channel + SWITCH_COMMANDS_OFFSET) =
                    SWITCH_COMMANDS;
        }
        return image;
    }
} // namespace

In4TestFixture::In4TestFixture()
{
    // HostTestFixture has reset the emulated hardware and the system time; setup() initializes the application.
    resetGlobalBcu(&bcu);
}

uint32_t primaryObject(uint32_t input)
{
    return COMOBJ_PRIMARY1 + input - 1;
}

uint16_t objectAddress(uint32_t object)
{
    return groupAddress(GROUP_MAIN, GROUP_MIDDLE, object + 1);
}

In4Device::In4Device(const std::vector<uint8_t>& types) :
    ScenarioDevice(&bcu)
{
    REQUIRE(bcu.userEeprom->startAddr() == USER_EEPROM_START);
    bcu.progPin = NO_PROGRAMMING_PIN;
    start(eepromImage(types), MANUFACTURER_ID, DEVICE_TYPE, APPLICATION_VERSION);
}

void In4Device::setInput(uint32_t input, bool value)
{
    requireValidInput(input);
    digitalWrite(inputPins[input - 1], value);
    advanceTime(1); // the debouncer sees the new value and starts the debounce time
    advanceTime(DEBOUNCE_MS);
}

size_t In4Device::sentCountOfInput(uint32_t input) const
{
    requireValidInput(input);
    const uint32_t channel = input - 1;
    return sentCount(objectAddress(COMOBJ_PRIMARY1 + channel), APCI_GROUP_VALUE_WRITE_PDU) +
           sentCount(objectAddress(COMOBJ_SECONDARY1 + channel), APCI_GROUP_VALUE_WRITE_PDU) +
           sentCount(objectAddress(COMOBJ_LOCK1 + channel), APCI_GROUP_VALUE_WRITE_PDU);
}
