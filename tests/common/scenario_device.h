/*
 *  scenario_device.h - Steps and observations of scenario tests of the applications on the host
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef SCENARIO_DEVICE_H_
#define SCENARIO_DEVICE_H_

#include "host_test.h"
#include <sblib/eib/apci.h>
#include <cstddef>
#include <cstdint>
#include <vector>

/** Group address 'main/middle/sub' as 16 bit value of the address table. */
constexpr uint16_t groupAddress(unsigned main, unsigned middle, unsigned sub)
{
    return static_cast<uint16_t>((main << 11) | (middle << 8) | sub);
}

constexpr uint8_t OCTET_BITS = 8;          //!< bits of an octet
constexpr uint16_t LOW_OCTET_MASK = 0x00FF; //!< low octet of a 16 bit value
constexpr uint32_t LOWEST_BIT_MASK = 0x01;  //!< bit 0

/** High octet of a 16 bit value, which tables and telegrams hold first. */
constexpr uint8_t highOctet(const uint16_t value)
{
    return static_cast<uint8_t>(value >> OCTET_BITS);
}

/** Low octet of a 16 bit value. */
constexpr uint8_t lowOctet(const uint16_t value)
{
    return static_cast<uint8_t>(value & LOW_OCTET_MASK);
}

/** True if bit number bit (0 = least significant bit) of value is set. */
constexpr bool bitIsSet(const uint32_t value, const uint8_t bit)
{
    return ((value >> bit) & LOWEST_BIT_MASK) != 0;
}

/** A telegram the device under test has sent. */
struct SentTelegram
{
    uint16_t destination;      //!< destination address
    uint16_t apci;             //!< APCI, e.g. APCI_GROUP_VALUE_WRITE_PDU
    unsigned value;            //!< value of a 6 bit telegram, else the first data byte
    std::vector<uint8_t> data; //!< data bytes, for a 6 bit telegram its value
};

/**
 * @brief An application on the host for scenario tests: group telegrams in, sent telegrams out.
 * @details Runs the application with its global BCU and the emulated BCU of the sblib test framework. Time only
 *          passes in advanceTime(); after every step the application cycle runs until nothing more is sent. Every
 *          sent telegram is logged and acknowledged. Works with every BCU derived from BcuDefault (BCU1, BCU2,
 *          MASK0701). The fixture of the test project must exist before start() and as long as the device.
 *          Outputs, inputs and parameters of the application belong to a class of the test project, which derives
 *          from this one or holds it.
 */
class ScenarioDevice
{
public:
    /** @param currentBcu - the global BCU of the application */
    explicit ScenarioDevice(BcuDefault* currentBcu);
    ~ScenarioDevice();

    /**
     * @brief Starts the application as at power-up and discards the telegrams it sends while starting.
     * @details Loads the EEPROM image into the user EEPROM and the flash sector behind it, calls bcu.begin() and
     *          setup() of the application, starts the bus, runs the application cycle until it is quiet and
     *          clears the sent telegrams.
     *
     * @param eepromImage - image of the user EEPROM from its start address
     * @param manufacturer - the manufacturer ID for bcu.begin()
     * @param deviceType - the device type for bcu.begin()
     * @param version - the version of the application program for bcu.begin()
     */
    void start(const std::vector<uint8_t>& eepromImage, int manufacturer, int deviceType, int version);
    /**
     * @brief As start(), but the telegrams the application sends while starting stay observable, e.g. the
     *        reaction after bus voltage return.
     */
    void startKeepingSent(const std::vector<uint8_t>& eepromImage, int32_t manufacturer, int32_t deviceType,
                          int32_t version);

    // --- steps ---
    /** A group write telegram with a 6 bit value (DPT 1, 2, 3) on the group address. */
    void receiveWrite(uint16_t address, unsigned value);
    /** A group write telegram with 1 to 14 data bytes (DPT 5, 7, 9, ...) on the group address. */
    void receiveWriteData(uint16_t address, const std::vector<uint8_t>& data);
    /**
     * @brief A group response telegram with a 6 bit value on the group address, e.g. the answer to a read request
     *        the device has sent.
     * @details The object takes the value only if its update flag is set, a group write needs its write flag
     *          (sblib/src/eib/com_objectsBCU1.cpp:140-150).
     */
    void receiveResponse(uint16_t address, uint32_t value);
    /** As receiveResponse(), with 1 to 14 data bytes (DPT 5, 7, 9, ...). */
    void receiveResponseData(uint16_t address, const std::vector<uint8_t>& data);
    /** A group read request on the group address. */
    void receiveRead(uint16_t address);
    /** Lets time pass and runs the application cycle. */
    void advanceTime(unsigned milliseconds);

    // --- observations ---
    /** Values of the telegrams with this APCI sent on the address since the last clearSent(). */
    [[nodiscard]] std::vector<unsigned> sentValues(uint16_t address, ApciCommand apci) const;
    /** Number of the telegrams with this APCI sent on the address since the last clearSent(). */
    [[nodiscard]] size_t sentCount(uint16_t address, ApciCommand apci) const;
    /** Number of all telegrams sent since the last clearSent(). */
    [[nodiscard]] size_t sentCount() const;
    /** All telegrams sent since the last clearSent(), in sending order. */
    [[nodiscard]] const std::vector<SentTelegram>& sentTelegrams() const;
    void clearSent();

    /**
     * @brief Moves the bus out of Bus::INIT after bcu.begin() and removes the group telegram rate limit, see
     *        @ref startBusAfterSetup. For a test project that restarts the application itself.
     */
    void startBus();
    /**
     * @brief Runs the application cycle until nothing more is sent, at most 64 passes, then the case fails.
     * @details One pass is one run of the main loop: loop() of the application, the BCU loop until a group
     *          telegram is queued, the telegram is sent.
     */
    void settle();

private:
    void transmitQueuedTelegram();
    void receiveTelegram(uint16_t address, uint8_t apci, const std::vector<uint8_t>& data);

    BcuDefault* currentBcu;
    std::vector<SentTelegram> sent;
};

#endif /* SCENARIO_DEVICE_H_ */
