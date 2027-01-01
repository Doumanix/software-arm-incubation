/*
 *  counter_value.cpp - Value of a counter or of a rate as the type of a group object: the conversion both use.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "counter_value.h"

#include <cstring>
#include <limits>

namespace
{
    constexpr unsigned OCTET_BITS = 8;
    constexpr unsigned HALF_BITS = 32;
    constexpr unsigned WIDE_BITS = 128;
    constexpr unsigned WORD_BITS = 64;
    constexpr uint64_t HALF_Msk = 0xFFFFFFFF;

    /// A 128 bit number. The numbers of the conversion stay below 2^112, the operations do not check for overflow.
    struct Wide
    {
        uint64_t high;
        uint64_t low;
    };

    /// a * b without overflow
    Wide multiply(const uint64_t a, const uint64_t b)
    {
        const uint64_t aLow = a & HALF_Msk;
        const uint64_t aHigh = a >> HALF_BITS;
        const uint64_t bLow = b & HALF_Msk;
        const uint64_t bHigh = b >> HALF_BITS;
        const uint64_t lowLow = aLow * bLow;
        const uint64_t lowHigh = aLow * bHigh;
        const uint64_t highLow = aHigh * bLow;
        const uint64_t middle = (lowLow >> HALF_BITS) + (lowHigh & HALF_Msk) + (highLow & HALF_Msk);
        Wide product{};
        product.low = (middle << HALF_BITS) | (lowLow & HALF_Msk);
        product.high = aHigh * bHigh + (lowHigh >> HALF_BITS) + (highLow >> HALF_BITS) + (middle >> HALF_BITS);
        return product;
    }

    Wide multiply(const Wide& a, const uint32_t b)
    {
        Wide product = multiply(a.low, b);
        product.high += a.high * b;
        return product;
    }

    Wide add(const Wide& a, const uint64_t b)
    {
        Wide sum{a.high, a.low + b};
        if (sum.low < a.low)
        {
            sum.high++;
        }
        return sum;
    }

    /// The bit @p position (0: the least significant one) of @p number
    uint64_t bitAt(const Wide& number, const unsigned position)
    {
        if (position >= WORD_BITS)
        {
            return (number.high >> (position - WORD_BITS)) & 1;
        }
        return (number.low >> position) & 1;
    }

    /// n / divisor, the remainder goes to @p remainder; the divisor is less than 2^63
    Wide divide(const Wide& n, const uint64_t divisor, uint64_t& remainder)
    {
        Wide quotient{0, 0};
        uint64_t rest = 0;
        for (unsigned bit = WIDE_BITS; bit > 0; bit--)
        {
            rest = (rest << 1) | bitAt(n, bit - 1);
            quotient.high = (quotient.high << 1) | (quotient.low >> (WORD_BITS - 1));
            quotient.low <<= 1;
            if (rest >= divisor)
            {
                rest -= divisor;
                quotient.low |= 1;
            }
        }
        remainder = rest;
        return quotient;
    }

    /// floor(count * multiplier * scale / (divisor1 * divisor2)), the greatest 64 bit number if that is more
    uint64_t scaled(const uint64_t count, const uint32_t multiplier, const uint32_t scale, const uint64_t divisor1,
                    const uint64_t divisor2)
    {
        uint64_t rest = 0;
        const Wide numerator = multiply(multiply(count, multiplier), scale);
        const Wide inner = divide(numerator, divisor1, rest);
        const Wide outer = divide(inner, divisor2, rest);
        if (outer.high != 0)
        {
            return std::numeric_limits<uint64_t>::max();
        }
        return outer.low;
    }

    float toFloat(const Wide& number)
    {
        constexpr float WORD_FACTOR = 18446744073709551616.0f; // 2^64
        return static_cast<float>(number.high) * WORD_FACTOR + static_cast<float>(number.low);
    }

    // The whole number types
    constexpr uint32_t OCTET_1_MAX = 0xFF;
    constexpr uint32_t OCTET_1_Msk = 0xFF;
    constexpr uint32_t OCTETS_2_UNSIGNED_MAX = 0xFFFF;
    constexpr uint32_t OCTETS_2_SIGNED_MAX = 0x7FFF;
    constexpr uint32_t OCTETS_2_SIGNED_MIN_MAGNITUDE = 0x8000;
    constexpr uint32_t OCTETS_2_Msk = 0xFFFF;
    constexpr uint32_t OCTETS_4_UNSIGNED_MAX = 0xFFFFFFFF;
    constexpr uint32_t OCTETS_4_SIGNED_MAX = 0x7FFFFFFF;
    constexpr uint32_t OCTETS_4_SIGNED_MIN_MAGNITUDE = 0x80000000;
    constexpr uint32_t OCTETS_4_Msk = 0xFFFFFFFF;

    // DPT 9: sign (bit 15), exponent (bits 11 to 14) and a mantissa of 11 bits in two's complement, the unit is 0.01
    constexpr unsigned DPT9_SIGN_Msk = 0x8000;
    constexpr unsigned DPT9_EXPONENT_Pos = 11;
    constexpr uint32_t DPT9_EXPONENT_Msk = 0xF;
    constexpr unsigned DPT9_EXPONENT_MAX = 15;
    constexpr uint32_t DPT9_MANTISSA_Msk = 0x7FF;
    constexpr uint32_t DPT9_MANTISSA_MAX = 2047;
    constexpr uint32_t DPT9_MANTISSA_NEGATIVE_MAX = 2048;
    constexpr uint32_t DPT9_INVALID = 0x7FFF;
    constexpr uint32_t DPT9_SCALE = 100;
    /// The number is calculated in half hundredths, so that the rounding to the mantissa sees the exact value
    constexpr uint32_t DPT9_HALF_STEPS = 2;
    constexpr uint32_t DPT9_HALF_SCALE = DPT9_SCALE * DPT9_HALF_STEPS;
    /// The greatest magnitudes in half hundredths: 7FFFh itself is "invalid", so the greatest valid value is 7FFEh
    constexpr uint64_t DPT9_POSITIVE_MAX =
            (static_cast<uint64_t>(DPT9_MANTISSA_MAX - 1) << DPT9_EXPONENT_MAX) * DPT9_HALF_STEPS;
    constexpr uint64_t DPT9_NEGATIVE_MAX =
            (static_cast<uint64_t>(DPT9_MANTISSA_NEGATIVE_MAX) << DPT9_EXPONENT_MAX) * DPT9_HALF_STEPS;

    // DPT 14: IEEE 754 single
    constexpr unsigned FLOAT_SIGN_Pos = 31;
    constexpr unsigned FLOAT_EXPONENT_Pos = 23;
    constexpr uint32_t FLOAT_EXPONENT_Msk = 0xFF;
    constexpr uint32_t FLOAT_MANTISSA_Msk = 0x7FFFFF;
    constexpr uint32_t FLOAT_HIDDEN_BIT = 0x800000;
    constexpr int FLOAT_EXPONENT_OFFSET = 150;        //!< the value is mantissa * 2^(exponent field - 150)
    constexpr int FLOAT_DENORMAL_EXPONENT = -149;     //!< the exponent of the mantissa without the hidden bit
    constexpr int FLOAT_WHOLE_SHIFT_MAX = 39;         //!< the mantissa of 24 bit shifted this far stays below 2^63
    constexpr unsigned FLOAT_FRACTION_SHIFT_MAX = 32; //!< the divisor 2^32 is the greatest one the conversion uses
    constexpr unsigned FLOAT_MANTISSA_BITS = 24;
    constexpr unsigned FLOAT_QUOTIENT_BITS = 26; //!< a quotient of this many bits is rounded to the 24 bit mantissa
    constexpr uint32_t FLOAT_EXPONENT_BIAS = 127;

    /// The raw DPT 9 value of @p halfHundredths, a magnitude in units of 0.005: the mantissa at the exponent e is the
    /// number divided by 2^(e + 1), rounded half up, so it is rounded once and from the exact value
    uint32_t dpt9Raw(bool negative, uint64_t halfHundredths)
    {
        if (halfHundredths == 0)
        {
            return 0;
        }
        uint64_t limit = DPT9_POSITIVE_MAX;
        uint32_t mantissaMax = DPT9_MANTISSA_MAX;
        if (negative)
        {
            limit = DPT9_NEGATIVE_MAX;
            mantissaMax = DPT9_MANTISSA_NEGATIVE_MAX;
        }
        if (halfHundredths > limit)
        {
            halfHundredths = limit;
        }
        unsigned exponent = 0;
        uint64_t mantissa = (halfHundredths + 1) >> 1;
        while ((mantissa > mantissaMax) && (exponent < DPT9_EXPONENT_MAX))
        {
            exponent++;
            mantissa = (halfHundredths + (static_cast<uint64_t>(1) << exponent)) >> (exponent + 1);
        }
        uint32_t mantissaBits = static_cast<uint32_t>(mantissa);
        uint32_t sign = 0;
        if (negative)
        {
            mantissaBits = (0 - mantissaBits) & DPT9_MANTISSA_Msk;
            sign = DPT9_SIGN_Msk;
        }
        return sign | (exponent << DPT9_EXPONENT_Pos) | mantissaBits;
    }

    /// The hundredths of a DPT 9 value: magnitude and sign; false for "invalid"
    bool dpt9Decode(const uint32_t value, bool& negative, uint64_t& numerator, uint64_t& denominator)
    {
        if (value == DPT9_INVALID)
        {
            return false;
        }
        const unsigned exponent = (value >> DPT9_EXPONENT_Pos) & DPT9_EXPONENT_Msk;
        uint32_t mantissa = value & DPT9_MANTISSA_Msk;
        negative = (value & DPT9_SIGN_Msk) != 0;
        if (negative)
        {
            mantissa = DPT9_MANTISSA_NEGATIVE_MAX - mantissa;
        }
        numerator = static_cast<uint64_t>(mantissa) << exponent;
        denominator = DPT9_SCALE;
        return true;
    }

    unsigned bitLength(uint64_t number)
    {
        unsigned length = 0;
        while (number != 0)
        {
            length++;
            number >>= 1;
        }
        return length;
    }

    unsigned bitLength(const Wide& number)
    {
        if (number.high != 0)
        {
            return WORD_BITS + bitLength(number.high);
        }
        return bitLength(number.low);
    }

    Wide shiftLeft(const Wide& number, const unsigned shift)
    {
        if (shift == 0)
        {
            return number;
        }
        if (shift >= WORD_BITS)
        {
            return Wide{number.low << (shift - WORD_BITS), 0};
        }
        return Wide{(number.high << shift) | (number.low >> (WORD_BITS - shift)), number.low << shift};
    }

    /// The raw DPT 14 value of count * multiplier / (divisor1 * divisor2): the numerator is shifted left first, so the
    /// quotient has more bits than a float holds and the fraction of a small value is not lost; the last step is one
    /// rounding to a float
    uint32_t dpt14Raw(const bool negative, const uint64_t count, const uint32_t multiplier, const uint64_t divisor1,
                      const uint64_t divisor2)
    {
        const Wide numerator = multiply(count, multiplier);
        const unsigned denominatorBits = bitLength(divisor1) + bitLength(divisor2);
        const unsigned numeratorBits = bitLength(numerator);
        unsigned shift = 0;
        if (numeratorBits < FLOAT_QUOTIENT_BITS + denominatorBits)
        {
            shift = FLOAT_QUOTIENT_BITS + denominatorBits - numeratorBits; // at most 108 bit with the numerator
        }
        uint64_t restInner = 0;
        uint64_t restOuter = 0;
        const Wide inner = divide(shiftLeft(numerator, shift), divisor1, restInner);
        Wide quotient = divide(inner, divisor2, restOuter);
        if ((restInner != 0) || (restOuter != 0))
        {
            quotient.low |= 1; // sticky bit: a quotient that was cut off must not look like a tie when it is rounded
        }

        // 2^-shift as a float: the exponent field is 127 - shift
        const uint32_t factorBits = (FLOAT_EXPONENT_BIAS - shift) << FLOAT_EXPONENT_Pos;
        float factor = 0;
        std::memcpy(&factor, &factorBits, sizeof(factor));
        float number = toFloat(quotient) * factor;
        if (negative && (number != 0))
        {
            number = -number;
        }
        uint32_t bits = 0;
        std::memcpy(&bits, &number, sizeof(bits));
        return bits;
    }

    /// @p mantissa shifted right by @p dropped bits, rounded half up
    uint64_t shiftRightRounded(const uint64_t mantissa, const unsigned dropped)
    {
        if (dropped == 0)
        {
            return mantissa;
        }
        if (dropped > FLOAT_MANTISSA_BITS)
        {
            return 0;
        }
        return (mantissa + (static_cast<uint64_t>(1) << (dropped - 1))) >> dropped;
    }

    /// The number of a DPT 14 value as numerator / denominator (a power of 2); false for NaN, infinite and a number
    /// that is too big. What is less than 2^-32 is given up to the limit of the denominator.
    bool dpt14Decode(const uint32_t value, bool& negative, uint64_t& numerator, uint64_t& denominator)
    {
        const uint32_t exponentField = (value >> FLOAT_EXPONENT_Pos) & FLOAT_EXPONENT_Msk;
        if (exponentField == FLOAT_EXPONENT_Msk)
        {
            return false;
        }
        negative = (value >> FLOAT_SIGN_Pos) != 0;
        uint64_t mantissa = value & FLOAT_MANTISSA_Msk;
        int exponent = FLOAT_DENORMAL_EXPONENT;
        if (exponentField != 0)
        {
            mantissa |= FLOAT_HIDDEN_BIT;
            exponent = static_cast<int>(exponentField) - FLOAT_EXPONENT_OFFSET;
        }
        if (exponent > FLOAT_WHOLE_SHIFT_MAX)
        {
            return false;
        }
        if (exponent >= 0)
        {
            numerator = mantissa << exponent;
            denominator = 1;
            return true;
        }
        const unsigned shift = static_cast<unsigned>(-exponent);
        unsigned dropped = 0;
        if (shift > FLOAT_FRACTION_SHIFT_MAX)
        {
            dropped = shift - FLOAT_FRACTION_SHIFT_MAX;
        }
        numerator = shiftRightRounded(mantissa, dropped);
        denominator = static_cast<uint64_t>(1) << (shift - dropped);
        return true;
    }
} // namespace

void CounterValue::set(const Kind newKind, const ComType newObjectType, const uint32_t newPositiveMax,
                       const uint32_t newNegativeMax, const uint32_t newValueMsk)
{
    kind = newKind;
    objectType = newObjectType;
    positiveMax = newPositiveMax;
    negativeMax = newNegativeMax;
    valueMsk = newValueMsk;
}

bool CounterValue::configure(const uint8_t code)
{
    kind = Kind::None;
    if (code == CODE_OCTET_1)
    {
        set(Kind::Whole, BYTE_1, OCTET_1_MAX, 0, OCTET_1_Msk);
    }
    else if (code == CODE_OCTETS_2_UNSIGNED)
    {
        set(Kind::Whole, BYTE_2, OCTETS_2_UNSIGNED_MAX, 0, OCTETS_2_Msk);
    }
    else if (code == CODE_OCTETS_2_SIGNED)
    {
        set(Kind::Whole, BYTE_2, OCTETS_2_SIGNED_MAX, OCTETS_2_SIGNED_MIN_MAGNITUDE, OCTETS_2_Msk);
    }
    else if (code == CODE_OCTETS_2_FLOAT)
    {
        set(Kind::Float2, BYTE_2, 0, 0, OCTETS_2_Msk);
    }
    else if (code == CODE_OCTETS_4_UNSIGNED)
    {
        set(Kind::Whole, BYTE_4, OCTETS_4_UNSIGNED_MAX, 0, OCTETS_4_Msk);
    }
    else if (code == CODE_OCTETS_4_SIGNED)
    {
        set(Kind::Whole, BYTE_4, OCTETS_4_SIGNED_MAX, OCTETS_4_SIGNED_MIN_MAGNITUDE, OCTETS_4_Msk);
    }
    else if (code == CODE_OCTETS_4_FLOAT)
    {
        set(Kind::Float4, BYTE_4, 0, 0, OCTETS_4_Msk);
    }
    return kind != Kind::None;
}

bool CounterValue::fits(ComObjects& comObjects, const int object) const
{
    return (kind != Kind::None) && (comObjects.objectType(object) == objectType);
}

void CounterValue::store(ComObjects& comObjects, const int object, uint32_t raw)
{
    uint8_t* value = comObjects.objectValuePtr(object);
    if (value == nullptr)
    {
        return;
    }
    const int size = comObjects.objectSize(object);
    for (int index = 0; index < size; index++)
    {
        value[index] = static_cast<uint8_t>(raw);
        raw >>= OCTET_BITS;
    }
}

uint32_t CounterValue::raw(const bool negative, const uint64_t count, const uint32_t multiplier,
                           const uint64_t divisor1, const uint64_t divisor2) const
{
    if (kind == Kind::Float2)
    {
        return dpt9Raw(negative, scaled(count, multiplier, DPT9_HALF_SCALE, divisor1, divisor2));
    }
    if (kind == Kind::Float4)
    {
        return dpt14Raw(negative, count, multiplier, divisor1, divisor2);
    }
    if (kind != Kind::Whole)
    {
        return 0;
    }

    uint64_t magnitude = scaled(count, multiplier, 1, divisor1, divisor2);
    uint32_t limit = positiveMax;
    if (negative)
    {
        limit = negativeMax; // an unsigned type holds no negative number: it holds 0
    }
    if (magnitude > limit)
    {
        magnitude = limit;
    }
    if (negative)
    {
        return (0 - static_cast<uint32_t>(magnitude)) & valueMsk;
    }
    return static_cast<uint32_t>(magnitude);
}

bool CounterValue::decode(const uint32_t rawValue, bool& negative, uint64_t& numerator, uint64_t& denominator) const
{
    const uint32_t value = rawValue & valueMsk;
    negative = false;
    denominator = 1;
    if (kind == Kind::Float2)
    {
        return dpt9Decode(value, negative, numerator, denominator);
    }
    if (kind == Kind::Float4)
    {
        return dpt14Decode(value, negative, numerator, denominator);
    }

    // a whole number: the values above the greatest one are negative, in two's complement
    numerator = value;
    negative = (negativeMax != 0) && (value > positiveMax);
    if (negative)
    {
        numerator = (0 - value) & valueMsk;
    }
    return true;
}

bool CounterValue::impulses(const uint32_t rawValue, const uint32_t pulses, const uint32_t multiplier,
                            const uint32_t divisor, int64_t& result) const
{
    bool negative = false;
    uint64_t numerator = 0;
    uint64_t denominator = 1;
    if ((kind == Kind::None) || !decode(rawValue, negative, numerator, denominator))
    {
        return false;
    }

    // impulses = value * pulses * divisor / multiplier with value = numerator / denominator; the quotient is rounded
    // up (a whole number type: the reading cuts off) or to the nearest number (DPT 9 and DPT 14)
    const uint64_t quotientDivisor = denominator * multiplier;
    uint64_t bias = quotientDivisor - 1;
    if (kind != Kind::Whole)
    {
        bias = quotientDivisor / 2;
    }
    const Wide product = multiply(multiply(numerator, pulses), divisor);
    uint64_t rest = 0;
    const Wide quotient = divide(add(product, bias), quotientDivisor, rest);
    if ((quotient.high != 0) || (quotient.low > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())))
    {
        return false;
    }
    result = static_cast<int64_t>(quotient.low);
    if (negative)
    {
        result = -result;
    }
    return true;
}
