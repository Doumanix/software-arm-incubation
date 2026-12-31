/*
 *  parameters.h - The parameters the ETS loaded into the device (application program 1).
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_PARAMETERS_H_
#define IN2_SYSTEMB_PARAMETERS_H_

#include <sblib/eibSYSTEMB.h>

#include <cstdint>

/// Size of the parameter segment of the ETS product, a smaller segment is not a valid download
constexpr uint32_t PARAMETER_SEGMENT_SIZE = 2008;

/// General parameters, offsets in the parameter segment
constexpr uint32_t STARTUP_DELAY_OFFSET = 0;    //!< 16 bit, seconds
constexpr uint32_t DEBOUNCE_TIME_OFFSET = 2;    //!< 8 bit, milliseconds
constexpr uint32_t OPERATION_CYCLE_OFFSET = 8;  //!< 16 bit, minutes, 0: "In operation" is sent once
constexpr uint32_t START_OPTIONS_OFFSET = 2004; //!< bit field, see READ_TOGGLE_STATUS_Pos
constexpr uint32_t DEVICE_TYPE_OFFSET = 2006;   //!< 8 bit, the device the product was configured for

/// Bit numbers of the bit fields count from the most significant bit, bit 0 is 80h
constexpr uint8_t FIRST_BIT_Msk = 0x80;
/// Bit of START_OPTIONS_OFFSET: request the status objects of the toggling inputs
constexpr uint8_t READ_TOGGLE_STATUS_Pos = 6;
constexpr uint8_t READ_TOGGLE_STATUS_Msk = FIRST_BIT_Msk >> READ_TOGGLE_STATUS_Pos;
/// Bit of START_OPTIONS_OFFSET: request the external objects of the logics
constexpr uint8_t READ_LOGIC_INPUTS_Pos = 7;
constexpr uint8_t READ_LOGIC_INPUTS_Msk = FIRST_BIT_Msk >> READ_LOGIC_INPUTS_Pos;

/// Parameters of the channels: channel n (from 0) starts at CHANNEL_PARAMETERS_START + n * CHANNEL_PARAMETERS_SIZE
constexpr uint32_t CHANNEL_PARAMETERS_START = 12;
constexpr uint32_t CHANNEL_PARAMETERS_SIZE = 48;

/// Time octets 8000h (8001h for the inputs of a pair): the channel has an additional object, no long keypress counts
constexpr uint16_t ADDITIONAL_OBJECT_TIME = 0x8000;
constexpr uint16_t PAIR_ADDITIONAL_OBJECT_TIME = 0x8001;

/// Octets of the parameters of a channel that every function reads
constexpr uint32_t CHANNEL_MAIN_TYPE_OFFSET = 1; //!< the function of the channel
constexpr uint32_t CHANNEL_SUB_TYPE_OFFSET = 3;  //!< the setting of the function
constexpr uint32_t CHANNEL_LOCK_OFFSET = 44;     //!< the action when the lock begins (contact state), 255: none

/// The two channels of a pair are the channels 2n and 2n + 1: they differ in the lowest bit of the number
constexpr uint8_t PAIR_PARTNER_Msk = 1;

/// The other channel of the pair that @p channel could belong to
constexpr uint8_t pairPartner(const uint8_t channel)
{
    return channel ^ PAIR_PARTNER_Msk;
}

/// The first (even) channel of the pair that @p channel could belong to
constexpr uint8_t pairFirst(const uint8_t channel)
{
    return channel & static_cast<uint8_t>(~PAIR_PARTNER_Msk);
}

/// Communication objects (numbers from 0 like the application interface of the sblib, the ETS counts from 1)
constexpr uint8_t OBJECTS_PER_CHANNEL = 6; //!< channel n starts at object n * OBJECTS_PER_CHANNEL
constexpr int OBJECT_IN_OPERATION = 216;   //!< "In operation", behind the objects of the channels

/// The logics: logic n (from 0) has the objects from OBJECT_LOGIC_FIRST + n * OBJECTS_PER_LOGIC
constexpr uint8_t LOGIC_COUNT = 8;
constexpr int OBJECT_LOGIC_FIRST = 192;
constexpr uint8_t OBJECTS_PER_LOGIC = 3;

constexpr uint32_t MILLISECONDS_PER_SECOND = 1000;
constexpr uint32_t SECONDS_PER_MINUTE = 60;
constexpr uint32_t MILLISECONDS_PER_MINUTE = SECONDS_PER_MINUTE * MILLISECONDS_PER_SECOND;

/**
 * @brief Reads the parameters of the application program 1 from the user EEPROM.
 * @details The parameter segment is the allocated segment of the interface object 4. It is valid if the address
 *          table, the association table, the group object table and the application program 1 are loaded, the segment
 *          has the size of the ETS product and the device type matches this device.
 */
class ApplicationParameters
{
public:
    explicit ApplicationParameters(SYSTEMB& bcuInstance);

    /**
     * @brief Looks for a valid parameter segment, call it again after a download.
     * @return true if the parameters can be read
     */
    [[nodiscard]] bool refresh();

    /// 8 bit parameter at @p offset of the parameter segment
    [[nodiscard]] uint8_t octet(uint32_t offset) const;
    /// 16 bit parameter (big endian) at @p offset of the parameter segment
    [[nodiscard]] uint16_t word(uint32_t offset) const;
    /// 8 bit parameter at @p offset of the parameters of @p channel
    [[nodiscard]] uint8_t channelOctet(uint8_t channel, uint32_t offset) const;
    /// 16 bit parameter (big endian) at @p offset of the parameters of @p channel
    [[nodiscard]] uint16_t channelWord(uint8_t channel, uint32_t offset) const;
    /// true if the bit with the bit number @p bitPos (0: most significant) is set in @p value
    [[nodiscard]] static bool bitSet(uint8_t value, uint8_t bitPos);

private:
    SYSTEMB& bcu;
    uint32_t segmentStart = 0;
};

#endif /* IN2_SYSTEMB_PARAMETERS_H_ */
