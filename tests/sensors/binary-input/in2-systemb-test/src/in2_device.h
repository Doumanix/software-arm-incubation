/*
 *  in2_device.h - The in2-systemb device on the host: download, inputs, time and the telegrams it sends.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_TEST_DEVICE_H_
#define IN2_TEST_DEVICE_H_

#include "ets_download.h"
#include "parameter_image.h"
#include "scenario_device.h"

#include <cstdint>
#include <vector>

/// Number of the group object "In operation" (ETS number 217)
constexpr uint16_t OBJECT_IN_OPERATION = 216;

/// Flags of a group object that sends and can be read (R, C, T) with the low priority
constexpr uint8_t FLAGS_READ_COMM_TRANS = COMCONF_READ | COMCONF_COMM | COMCONF_TRANS | COMCONF_PRIO_LOW;

/// The group address object @p objectNumber is linked to in the tests: 5/0/(number + 1)
constexpr uint16_t objectAddress(const uint16_t objectNumber)
{
    return groupAddress(5, 0, objectNumber + 1);
}

/**
 * @brief The device of the tests: the application on the global BCU, loaded like the ETS loads it.
 */
class In2Device : public ScenarioDevice
{
public:
    In2Device();

    /// Loads the application into the device like the ETS does, the device does not run it yet
    void download(const ParameterImage& image, const std::vector<GroupObjectSetup>& objects);

    /// Sets the load state of the interface object @p object (1 to 4) to unloaded, as an interrupted download leaves it
    void unload(uint8_t object);

    /// Starts the device as at power-up from what is in its user EEPROM; the telegrams of the start are dropped
    void powerUp();

    /// As powerUp(), the telegrams of the start stay observable
    void powerUpKeepingSent();

    /// Changes a parameter of the loaded application in the user EEPROM (a partial download)
    void changeParameter(uint32_t offset, uint8_t value);

    /// The application is not running: the loop for a device without application
    void stopApplication();

    /// Lets @p milliseconds pass in steps of @p stepMs milliseconds, the application runs in every step
    void advance(unsigned milliseconds, unsigned stepMs = 1);

private:
    /// The content of the user EEPROM, which the device keeps over a power-up
    static std::vector<uint8_t> userEepromContent();
};

#endif /* IN2_TEST_DEVICE_H_ */
