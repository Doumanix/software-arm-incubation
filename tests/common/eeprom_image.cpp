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

    // BCU1 user EEPROM, see bcu1GroupAddressOfObject() in the header
    constexpr unsigned Bcu1EepromStart = 0x100;
    constexpr unsigned Bcu1AssocTabPtr = 0x111;
    constexpr unsigned Bcu1AddrTabSize = 0x116;
    constexpr unsigned Bcu1AddrTab = 0x117;

    // MASK0701 user EEPROM, see mask0701GroupAddressOfObject() in the header
    constexpr unsigned MASK0701_EEPROM_START = 0x3F00;
    constexpr unsigned MASK0701_ADDR_TAB_PTR = 0x3F78;
    constexpr unsigned MASK0701_ASSOC_TAB_PTR = 0x3F7A;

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

    uint8_t byteAt(const EepromImage& image, unsigned address)
    {
        if ((address < image.startAddress) || (address - image.startAddress >= image.bytes.size()))
        {
            std::ostringstream message;
            message << "address 0x" << std::hex << address << " is outside the EEPROM image";
            throw std::runtime_error(message.str());
        }
        return image.bytes[address - image.startAddress];
    }

    /**
     * Group address of the object from an address table with its number of entries at addressCountField and the
     * entries behind it, and an association table at assocTable, as ComObjects::firstObjectAddr() searches them.
     */
    uint16_t groupAddressOfObject(const EepromImage& image, unsigned addressCountField, unsigned assocTable,
                                  unsigned object)
    {
        const unsigned addressCount = byteAt(image, addressCountField);
        const unsigned assocCount = byteAt(image, assocTable);
        for (unsigned entry = 0; entry < assocCount; entry++)
        {
            const unsigned addressIndex = byteAt(image, assocTable + 1 + 2 * entry);
            if ((byteAt(image, assocTable + 2 + 2 * entry) != object) || (addressIndex >= addressCount))
            {
                continue;
            }
            const unsigned address = addressCountField + 1 + 2 * addressIndex;
            return static_cast<uint16_t>((byteAt(image, address) << 8) | byteAt(image, address + 1));
        }
        return 0;
    }
} // namespace

EepromImage parseEepromImage(std::istream& text, const std::string& name)
{
    EepromImage image{0, {}};
    bool haveData = false;
    unsigned lineNumber = 0;
    unsigned shortLineNumber = 0; // a data line with less than 16 bytes, it must be the last one
    size_t shortLineCount = 0;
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
        if (shortLineNumber != 0)
        {
            formatError(name, shortLineNumber, "expected 16 bytes, found " + std::to_string(shortLineCount));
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
        if ((count == 0) || (count > BytesPerLine))
        {
            formatError(name, lineNumber, "expected 16 bytes, found " + std::to_string(count));
        }
        if (count < BytesPerLine)
        {
            shortLineNumber = lineNumber;
            shortLineCount = count;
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

uint16_t bcu1GroupAddressOfObject(const EepromImage& image, unsigned object)
{
    if (image.startAddress != Bcu1EepromStart)
    {
        throw std::runtime_error("the BCU1 EEPROM image does not start at 0x100");
    }

    static_assert(Bcu1AddrTab == Bcu1AddrTabSize + 1, "the entries follow the number of entries");
    const unsigned assocTable = Bcu1EepromStart + byteAt(image, Bcu1AssocTabPtr);
    return groupAddressOfObject(image, Bcu1AddrTabSize, assocTable, object);
}

uint16_t mask0701GroupAddressOfObject(const EepromImage& image, unsigned object)
{
    if (image.startAddress != MASK0701_EEPROM_START)
    {
        throw std::runtime_error("the MASK0701 EEPROM image does not start at 0x3f00");
    }

    const unsigned addressTable =
            byteAt(image, MASK0701_ADDR_TAB_PTR) | (byteAt(image, MASK0701_ADDR_TAB_PTR + 1) << 8);
    const unsigned assocTable =
            byteAt(image, MASK0701_ASSOC_TAB_PTR) | (byteAt(image, MASK0701_ASSOC_TAB_PTR + 1) << 8);
    return groupAddressOfObject(image, addressTable, assocTable, object);
}
