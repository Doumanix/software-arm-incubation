/*
 *  ets_download.h - Loads an application into a SYSTEM B device the way the ETS does.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_TEST_ETS_DOWNLOAD_H_
#define IN2_TEST_ETS_DOWNLOAD_H_

#include "parameter_image.h"

#include <sblib/eibSYSTEMB.h>

#include <cstdint>
#include <vector>

// Group object table: number of descriptors of the ETS product (KNX 03_05_01 4.18.6.2.4.1.1 Table 86 and 87); the
// address table has 2 octets and the association table 4 octets for each entry, each table starts with its length
constexpr uint16_t GROUP_OBJECT_COUNT = 277;
constexpr uint32_t LENGTH_FIELD_SIZE = 2;
constexpr uint32_t DESCRIPTOR_SIZE = 2;
constexpr uint32_t ADDRESS_ENTRY_SIZE = 2;
constexpr uint32_t ASSOCIATION_SIZE = 4;

/// The octets the tables of the ETS product take in the user EEPROM, without the parameters: @p addresses group
/// addresses with one association each
constexpr uint32_t tableOctets(const uint32_t addresses)
{
    return (LENGTH_FIELD_SIZE + GROUP_OBJECT_COUNT * DESCRIPTOR_SIZE) +
           (LENGTH_FIELD_SIZE + addresses * ADDRESS_ENTRY_SIZE) + (LENGTH_FIELD_SIZE + addresses * ASSOCIATION_SIZE);
}

/// A group object with its group address, as the ETS puts it into the tables of the device
struct GroupObjectSetup
{
    uint16_t number;       //!< number of the object, from 0 like the application interface of the sblib
    uint8_t flags;         //!< upper octet of the group object descriptor, COMCONF_* of the sblib
    uint16_t groupAddress; //!< the group address the object is linked to
    uint8_t type = 0;      //!< the value type of the descriptor (BIT_* and BYTE_* of the sblib), 0 is 1 bit
};

/// The tables and segments the ETS loads into the interface objects 1 to 4
struct EtsApplication
{
    std::vector<uint8_t> addressTable;     //!< interface object 1
    std::vector<uint8_t> associationTable; //!< interface object 2
    std::vector<uint8_t> groupObjectTable; //!< interface object 3
    std::vector<uint8_t> parameters;       //!< interface object 4
};

/**
 * @brief The tables for the group objects, with the parameters of @p image.
 * @details The group object table has the number of descriptors of the ETS product, a descriptor without flags is
 *          an object that is not used.
 */
EtsApplication makeEtsApplication(const ParameterImage& image, const std::vector<GroupObjectSetup>& objects);

/**
 * @brief Loads @p application into @p device with the connection oriented memory and property services of the ETS.
 * @details The load procedure of the application program: unload the interface objects, load the segments of the
 *          objects 3, 4, 1 and 2 with data relative allocation, write the version, load completed. The device must be
 *          the global BCU of the application.
 */
void downloadLikeEts(SYSTEMB& device, const EtsApplication& application);

/**
 * @brief Reads one element of a property of an interface object with A_PropertyValue_Read, as the ETS does before a
 *        download, and checks the response.
 * @param device     the global BCU of the application
 * @param objectIdx  index of the interface object, 0 is the device object
 * @param propertyId the property
 * @param value      the octets the device must answer with
 */
void readPropertyLikeEts(SYSTEMB& device, uint8_t objectIdx, uint8_t propertyId, const std::vector<uint8_t>& value);

#endif /* IN2_TEST_ETS_DOWNLOAD_H_ */
