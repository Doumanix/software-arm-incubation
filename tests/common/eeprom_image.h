/*
 *  eeprom_image.h - EEPROM image of a device from a text file, for the host tests of the applications
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef EEPROM_IMAGE_H_
#define EEPROM_IMAGE_H_

#include <cstdint>
#include <istream>
#include <string>
#include <vector>

/** An EEPROM image: the bytes from a start address on, e.g. as read from a device after an ETS download. */
struct EepromImage
{
    unsigned startAddress;      //!< address of bytes[0]
    std::vector<uint8_t> bytes; //!< the bytes without gaps, for ScenarioDevice::start()
};

/**
 * @brief Reads an EEPROM image in the text format of the host tests.
 * @details Lines starting with '#' are comments (source of the image, SHA-256 of the read bytes, ETS project and
 *          device, date), empty lines are ignored. Every other line holds 16 bytes at an address, all in hex:
 *          @code
 *          0100: ff 32 9f 00 04 20 60 01 fe 11 40 00 00 ff e0 63
 *          @endcode
 *          The first data line gives the start address, every further one follows its predecessor without a gap.
 *          Only the last data line may hold less than 16 bytes, for an image that does not end before an address
 *          that is a multiple of 16 (e.g. MASK0701 up to 0x4905).
 *
 * @param text - the text of the image
 * @param name - name of the image for the error messages, e.g. the file name
 * @return the image
 * @throws std::runtime_error with name and line on a format error: no data line, address or byte not 4 or 2 hex
 *         digits, a line with more than 16 bytes or without bytes, a line with less than 16 bytes that is not the
 *         last data line, an address that does not follow the previous line
 */
EepromImage parseEepromImage(std::istream& text, const std::string& name);

/**
 * @brief Reads an EEPROM image from a text file, see parseEepromImage().
 * @throws std::runtime_error if the file cannot be opened or on a format error
 */
EepromImage loadEepromImage(const std::string& fileName);

/**
 * @brief Group address of a communication object of a BCU1 image, as the BCU1 sends it.
 * @details The first entry of the object in the association table whose address index points into the address table,
 *          as ComObjects::firstObjectAddr() does (sblib/src/eib/com_objects.cpp:330). Places of the BCU1 tables in
 *          the user EEPROM (sblib/inc/sblib/eib/userEepromBCU1.h:136, 141, 142; KNX Standard v3.0.0 03_05_01
 *          chapters 4.16 and 4.17): 0x116 number of entries of the address table including the own individual
 *          address, 0x117 the entries with 2 bytes each; 0x111 low byte of the address of the association table,
 *          which holds its number of entries and then pairs of address index and object number. Address index i is
 *          entry i of the address table (index 0 is the own address); an index outside the table means no address.
 *
 * @param image - an image of the BCU1 user EEPROM from 0x100
 * @param object - number of the communication object
 * @return the group address, 0 if the object has none
 * @throws std::runtime_error if the image does not start at 0x100 or a table lies outside the image
 */
uint16_t bcu1GroupAddressOfObject(const EepromImage& image, unsigned object);

/**
 * @brief Group address of a communication object of a MASK0701 (BIM112) image, as the device sends it.
 * @details The counterpart of bcu1GroupAddressOfObject(): the same search as ComObjects::firstObjectAddr()
 *          (sblib/src/eib/com_objects.cpp:331), but the tables lie where the system fields of the image point to.
 *          The user EEPROM starts at 0x3f00 (sblib/inc/sblib/eib/userEepromMASK0701.h:25), its system fields are those of
 *          the BCU2 moved down by 0x300 (userEepromMASK0701.h:40, userEepromBCU2.h:181): 0x3f78 address of the address
 *          table, 0x3f7a address of the association table (userEepromBCU2.h:260, 261), 2 bytes each with the low byte
 *          first (UserEeprom::field16(), sblib/src/eib/userEeprom.cpp:234). Both tables are laid out as at the BCU1:
 *          MASK0701 uses AddrTablesMASK0701 (sblib/src/eib/mask0701.cpp:16), that is AddrTablesBCU2 with the layout of
 *          AddrTables() (sblib/inc/sblib/eib/addr_tablesMASK0701.h:21, addr_tablesBCU2.h:20, addr_tables.h:71): 1 octet
 *          number of entries, the first entry of the address table is the own individual address.
 *
 * @param image - an image of the MASK0701 user EEPROM from 0x3f00
 * @param object - number of the communication object
 * @return the group address, 0 if the object has none
 * @throws std::runtime_error if the image does not start at 0x3f00 or a pointer or table lies outside the image
 */
uint16_t mask0701GroupAddressOfObject(const EepromImage& image, unsigned object);

#endif /* EEPROM_IMAGE_H_ */
