/*
 *  toggle_value_list.h - The values an input toggles between, and the one it sent last.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_SYSTEMB_TOGGLE_VALUE_LIST_H_
#define IN2_SYSTEMB_TOGGLE_VALUE_LIST_H_

#include "parameters.h"
#include "value_field.h"

#include <sblib/eib/com_objects.h>

#include <cstdint>

/**
 * @brief Two to four values of one type and the place of the value that was sent last.
 * @details The type is the same for all values (the octet at offset 33), the values are the fields at the offsets 4, 8,
 *          12 and 16 as far as the number of values (offset 2) says. A number or a type this class does not know makes
 *          the list invalid. The place is unknown after the start and when the status object holds none of the values.
 *          The octet at offset 45 selects what comes after the last value: the first one (overrun) or the last one
 *          again (limit stop).
 */
class ToggleValueList
{
public:
    /// The most values a list has
    static constexpr uint8_t MAX_VALUES = 4;

    /**
     * @brief Reads the values of @p channel and forgets the place.
     * @param parameters  the loaded parameters
     * @param channel     the channel, from 0
     * @return true if the number of values and the type are known
     */
    [[nodiscard]] bool configure(const ApplicationParameters& parameters, uint8_t channel);

    /// The place of the last value is not known
    void forgetPlace();

    /// Forgets all values: the list is not valid
    void clear();

    /// true if the list has values
    [[nodiscard]] bool valid() const { return count != 0; }

    /**
     * @brief Takes the next or the previous value, the place moves to it.
     * @param forward  true for the next value, false for the previous one
     * @return the value to send; with an unknown place the first one going forward, the last one going back
     */
    [[nodiscard]] const ValueField& step(bool forward);

    /// Takes the value at @p index (from 0), the place moves to it; the caller checks hasValue()
    [[nodiscard]] const ValueField& select(uint8_t index);

    /// true if the list has a value at @p index (from 0)
    [[nodiscard]] bool hasValue(uint8_t index) const { return index < count; }

    /// The index of the last value, the list must be valid
    [[nodiscard]] uint8_t lastIndex() const { return static_cast<uint8_t>(count - 1); }

    /// true if the last value that was sent is the first one
    [[nodiscard]] bool onFirst() const { return place == 0; }

    /// The value 0 of the type of the list, to send
    [[nodiscard]] const ValueField& zero() const { return zeroValue; }

    /// The scene number of the last value with the bit that saves the scene; empty if there is none or no scene
    [[nodiscard]] ValueField sceneToSave() const;

    /// true if the type of the list has a status object (object 1)
    [[nodiscard]] bool hasStatus() const { return statusObject; }

    /// The status object holds @p object: the place moves to the first value that equals it, or becomes unknown
    void followStatus(ComObjects& comObjects, int object);

private:
    static constexpr uint8_t UNKNOWN_PLACE = 0xFF;

    /// The place after the one of the last value that was sent: the first value of the list for an unknown place
    [[nodiscard]] uint8_t nextPlace() const;

    /// The place before it: the last value of the list for an unknown place
    [[nodiscard]] uint8_t previousPlace() const;

    ValueField values[MAX_VALUES];
    ValueField zeroValue;
    uint8_t count = 0;
    uint8_t place = UNKNOWN_PLACE;
    bool overrun = false;
    bool scene = false;
    bool statusObject = false;
};

#endif /* IN2_SYSTEMB_TOGGLE_VALUE_LIST_H_ */
