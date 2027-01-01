/*
 *  counter_value.h - Value of a counter or of a rate as the type of a group object: the conversion both use.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_COUNTER_VALUE_H_
#define IN2_SYSTEMB_COUNTER_VALUE_H_

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief The type of the group object that holds a meter reading or a momentary value, and the conversion to it.
 * @details The octet of the parameters names the type: 1 octet (DPT 5.005), 2 octets unsigned or signed, DPT 9, 4
 *          octets unsigned or signed, DPT 14. Whole numbers cut off what is behind the point, DPT 9 keeps hundredths
 *          and rounds the exact value once to the 11 bit mantissa (half up), DPT 14 keeps the fraction of the float. A
 *          value that does not fit the type becomes the greatest value of the type, or the least one for a negative
 *          value (the greatest valid DPT 9 value is 7FFEh, 7FFFh means "invalid"). The conversion calculates without
 *          overflow: the impulses are 64 bit and the products of the parameters are wider than that.
 */
class CounterValue
{
public:
    // The octets that name the type (the octet at offset 33 of the channel, 12 for the momentary value)
    static constexpr uint8_t CODE_BIT_1 = 0;
    static constexpr uint8_t CODE_OCTET_1 = 2;
    static constexpr uint8_t CODE_OCTETS_2_FLOAT = 4; //!< DPT 9
    static constexpr uint8_t CODE_OCTETS_2_SIGNED = 5;
    static constexpr uint8_t CODE_OCTETS_4_SIGNED = 8;
    static constexpr uint8_t CODE_OCTETS_4_FLOAT = 9; //!< DPT 14
    static constexpr uint8_t CODE_OCTETS_4_UNSIGNED = 13;
    static constexpr uint8_t CODE_OCTETS_2_UNSIGNED = 14;

    /// The type of the code @p code; false if it is no type of a value (1 bit is no type of a value)
    [[nodiscard]] bool configure(uint8_t code);

    /// true if @p object has the object type of the value type
    [[nodiscard]] bool fits(ComObjects& comObjects, int object) const;

    /// Puts the raw value @p raw into @p object without sending it, the object keeps what is waiting to be sent
    static void store(ComObjects& comObjects, int object, uint32_t raw);

    /**
     * @brief The raw value of the object for the number count * multiplier / (divisor1 * divisor2).
     * @param negative    the number is negative: count is its magnitude
     * @param count       at most 2^63
     * @param multiplier  16 bit
     * @param divisor1    at least 1, at most 2^48
     * @param divisor2    at least 1, at most 2^32
     */
    [[nodiscard]] uint32_t raw(bool negative, uint64_t count, uint32_t multiplier, uint64_t divisor1,
                               uint64_t divisor2) const;

    /**
     * @brief The impulses for which the meter reading is the value @p raw, the inverse of raw() for the whole
     *        number of impulses: impulses = value * pulses * divisor / multiplier.
     * @details A whole number type gives the fewest impulses that read as the value (the reading cuts off), DPT 9 and
     *          DPT 14 the nearest number of impulses.
     * @return false if the value is not a number (NaN, infinite, DPT 9 "invalid") or too big for the calculation
     */
    [[nodiscard]] bool impulses(uint32_t rawValue, uint32_t pulses, uint32_t multiplier, uint32_t divisor,
                                int64_t& result) const;

private:
    enum class Kind : uint8_t
    {
        None,
        Whole,  //!< a whole number of 1, 2 or 4 octets, signed or not
        Float2, //!< DPT 9
        Float4  //!< DPT 14
    };

    void set(Kind newKind, ComType newObjectType, uint32_t newPositiveMax, uint32_t newNegativeMax,
             uint32_t newValueMsk);
    [[nodiscard]] bool decode(uint32_t rawValue, bool& negative, uint64_t& numerator, uint64_t& denominator) const;

    Kind kind = Kind::None;
    ComType objectType = BIT_1;
    uint32_t positiveMax = 0; //!< whole numbers: the greatest value
    uint32_t negativeMax = 0; //!< whole numbers: the magnitude of the least value, 0 for an unsigned type
    uint32_t valueMsk = 0;    //!< whole numbers: the bits of the type
};

#endif /* IN2_SYSTEMB_COUNTER_VALUE_H_ */
