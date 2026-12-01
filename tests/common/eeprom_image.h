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
 *
 * @param text - the text of the image
 * @param name - name of the image for the error messages, e.g. the file name
 * @return the image
 * @throws std::runtime_error with name and line on a format error: no data line, address or byte not 4 or 2 hex
 *         digits, a line with more or less than 16 bytes, an address that does not follow the previous line
 */
EepromImage parseEepromImage(std::istream& text, const std::string& name);

/**
 * @brief Reads an EEPROM image from a text file, see parseEepromImage().
 * @throws std::runtime_error if the file cannot be opened or on a format error
 */
EepromImage loadEepromImage(const std::string& fileName);

#endif /* EEPROM_IMAGE_H_ */
