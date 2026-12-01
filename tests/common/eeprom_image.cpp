/*
 *  eeprom_image.cpp - EEPROM image of a device from a text file, for the host tests of the applications
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "eeprom_image.h"
#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace
{
    constexpr size_t BytesPerLine = 16;
    constexpr size_t AddressDigits = 4;
    constexpr size_t ByteDigits = 2;

    [[noreturn]] void formatError(const std::string& name, unsigned lineNumber, const std::string& message)
    {
        throw std::runtime_error(name + ":" + std::to_string(lineNumber) + ": " + message);
    }

    /** Value of a hex number with exactly the given number of digits, -1 if it is not one. */
    long hexValue(const std::string& text, size_t digits)
    {
        if (text.size() != digits)
        {
            return -1;
        }
        for (size_t i = 0; i < text.size(); i++)
        {
            if (!std::isxdigit(static_cast<unsigned char>(text[i])))
            {
                return -1;
            }
        }
        return std::stol(text, nullptr, 16);
    }
} // namespace

EepromImage parseEepromImage(std::istream& text, const std::string& name)
{
    EepromImage image{0, {}};
    bool haveData = false;
    unsigned lineNumber = 0;
    std::string line;
    while (std::getline(text, line))
    {
        lineNumber++;
        std::istringstream fields(line);
        std::string address;
        if (!(fields >> address) || (address[0] == '#'))
        {
            continue; // empty line or comment
        }

        if ((address.back() != ':') || (hexValue(address.substr(0, address.size() - 1), AddressDigits) < 0))
        {
            formatError(name, lineNumber, "expected an address of 4 hex digits and ':', found '" + address + "'");
        }
        const unsigned lineAddress = static_cast<unsigned>(hexValue(address.substr(0, AddressDigits), AddressDigits));
        if (!haveData)
        {
            image.startAddress = lineAddress;
            haveData = true;
        }
        else if (lineAddress != image.startAddress + image.bytes.size())
        {
            formatError(name, lineNumber, "address " + address + " does not follow the previous line");
        }

        size_t count = 0;
        std::string byte;
        while (fields >> byte)
        {
            const long value = hexValue(byte, ByteDigits);
            if (value < 0)
            {
                formatError(name, lineNumber, "expected a byte of 2 hex digits, found '" + byte + "'");
            }
            image.bytes.push_back(static_cast<uint8_t>(value));
            count++;
        }
        if (count != BytesPerLine)
        {
            formatError(name, lineNumber, "expected 16 bytes, found " + std::to_string(count));
        }
    }

    if (!haveData)
    {
        formatError(name, lineNumber, "no data line");
    }
    return image;
}

EepromImage loadEepromImage(const std::string& fileName)
{
    std::ifstream file(fileName);
    if (!file)
    {
        throw std::runtime_error(fileName + ": cannot open the file");
    }
    return parseEepromImage(file, fileName);
}
