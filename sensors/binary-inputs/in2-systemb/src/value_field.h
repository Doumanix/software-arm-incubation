/*
 *  value_field.h - A value of the parameters that goes on the bus as it is: type and octets of the field.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_VALUE_FIELD_H_
#define IN2_SYSTEMB_VALUE_FIELD_H_

#include "parameters.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief A value that the function "Values" sends: the octet that names its type and the octets of its field.
 * @details The types are 1 bit, 2 bit, 1 octet, 2 octets (DPT 9 or DPT 7) and 3 octets (RGB or HSV). The octets of the
 *          field are in the order they go on the bus, the firmware does not convert them. Only as many octets as the
 *          type has are read, a field has 4. The value is sent only to a group object of the type that belongs to the
 *          value type (1 bit, 2 bit, 1 octet, 2 octets, 3 octets), as the size alone does not tell 1 bit, 2 bit and
 *          1 octet apart: a value is never written beyond the object, and never read beyond the field.
 */
class ValueField
{
public:
    // The octets that name the type of a value
    static constexpr uint8_t TYPE_BIT_1 = 14;
    static constexpr uint8_t TYPE_BIT_2 = 15;
    static constexpr uint8_t TYPE_OCTET_1 = 16;
    static constexpr uint8_t TYPE_OCTETS_2_FLOAT = 18;    //!< DPT 9
    static constexpr uint8_t TYPE_OCTETS_2_UNSIGNED = 19; //!< DPT 7
    static constexpr uint8_t TYPE_OCTETS_3 = 20;          //!< RGB or HSV

    /**
     * @brief Reads the type and the value; a type this class does not know makes the field empty.
     * @param parameters   the loaded parameters
     * @param channel      the channel, from 0
     * @param typeOffset   the octet with the type
     * @param valueOffset  the first octet of the field of the value
     */
    void configure(const ApplicationParameters& parameters, uint8_t channel, uint32_t typeOffset, uint32_t valueOffset);

    /**
     * @brief As configure(), with the type given as the octet that names it.
     * @param type         the type of the value (14 to 20)
     * @param parameters   the loaded parameters
     * @param channel      the channel, from 0
     * @param valueOffset  the first octet of the field of the value
     */
    void configureType(uint8_t type, const ApplicationParameters& parameters, uint8_t channel, uint32_t valueOffset);

    /// Makes the field hold @p newValue of the type @p type; a type this class does not know makes it empty
    void configureConstant(uint8_t type, uint32_t newValue);

    /// A copy of this field with the bits @p bits set in its value
    [[nodiscard]] ValueField withBits(uint32_t bits) const;

    /// true if @p object has the object type of the field and holds its value
    [[nodiscard]] bool matches(ComObjects& comObjects, int object) const;

    /// Forgets the value: the field is empty
    void clear();

    /// true if @p type is one of the types of a value
    [[nodiscard]] static bool isValueType(uint8_t type);

    /// true if the field has a value
    [[nodiscard]] bool valid() const { return octets != 0; }

    /// Writes the value into @p object and sends it, if the object has the object type of the value type
    void send(ComObjects& comObjects, int object) const;

private:
    uint8_t octets = 0;         //!< number of octets of the type, 0: no value
    ComType objectType = BIT_1; //!< the type of the group object the value is written to
    uint32_t value = 0;         //!< the octets of the field, the first one is the most significant
    uint32_t valueMsk = 0;      //!< the bits of the field that belong to the type
};

#endif /* IN2_SYSTEMB_VALUE_FIELD_H_ */
