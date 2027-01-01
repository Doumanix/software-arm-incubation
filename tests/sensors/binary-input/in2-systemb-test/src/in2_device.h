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

/// Number of inputs of the device
constexpr uint8_t CHANNELS = VARIANT_INPUTS;

/// Objects of a channel (numbers relative to its first object, ETS numbers 1 to 6)
constexpr uint16_t OBJECTS_PER_CHANNEL = 6;
constexpr uint16_t OBJECT_SWITCH = 0;     //!< switches, toggles or sends the state
constexpr uint16_t OBJECT_STATUS = 1;     //!< status for toggling
constexpr uint16_t OBJECT_ADDITIONAL = 2; //!< additional object
constexpr uint16_t OBJECT_LOCK = 5;       //!< lock object

/// Objects of a channel that dims (numbers relative to its first object); the objects 0 and 5 are as above
constexpr uint16_t OBJECT_DIM_COMMAND = 1; //!< relative dimming, 4 bit
constexpr uint16_t OBJECT_DIM_STATUS = 2;  //!< status for toggling
constexpr uint16_t OBJECT_DIM_VALUE = 3;   //!< status of the dim value, 1 byte (only with the threshold)

/// Objects of a channel that is set to blinds (numbers relative to its first object); the object 5 is as above
constexpr uint16_t OBJECT_BLIND_MOVE = 0;       //!< move up (0) or down (1)
constexpr uint16_t OBJECT_BLIND_STEP = 1;       //!< stop and step of the slats
constexpr uint16_t OBJECT_BLIND_STATUS = 2;     //!< status for toggling
constexpr uint16_t OBJECT_BLIND_GROUP_MOVE = 3; //!< group control "extra long": move
constexpr uint16_t OBJECT_BLIND_GROUP_STEP = 4; //!< group control "extra long": step

/// Objects of a channel that is set to a scene (numbers relative to its first object); the object 5 is as above
constexpr uint16_t OBJECT_SCENE = 2; //!< the scene number, with the bit 80h: save the scene

/// Objects of a channel with a short and a long keypress (relative numbers); 0, 1 and 5 are as above
constexpr uint16_t OBJECT_LONG = 2;        //!< the long keypress, and the group "long" of switching and values
constexpr uint16_t OBJECT_LONG_STATUS = 3; //!< status for toggling the long keypress
constexpr uint16_t OBJECT_EXTRA_LONG = 4;  //!< the group "extra long" of switching and values

/// Objects of a channel that sends values (numbers relative to its first object); the object 5 is as above
constexpr uint16_t OBJECT_VALUE = 0; //!< the value, of both inputs of a pair; OBJECT_ADDITIONAL (2) is the second value

/// Objects of a logic: logic n (from 0) starts at LOGIC_OBJECTS_FIRST + n * OBJECTS_PER_LOGIC (ETS numbers 193 to 216)
constexpr uint16_t LOGIC_OBJECTS_FIRST = 192;
constexpr uint16_t OBJECTS_PER_LOGIC = 3;
constexpr uint16_t OBJECT_LOGIC_EXTERNAL_A = 0; //!< relative to the first object of the logic
constexpr uint16_t OBJECT_LOGIC_EXTERNAL_B = 1;
constexpr uint16_t OBJECT_LOGIC_OUTPUT = 2;

/// Number of the object @p relativeObject of the logic @p logic (from 0)
constexpr uint16_t logicObject(const uint8_t logic, const uint16_t relativeObject)
{
    return LOGIC_OBJECTS_FIRST + logic * OBJECTS_PER_LOGIC + relativeObject;
}

/// Number of the object @p relativeObject of @p channel (from 0)
constexpr uint16_t channelObject(const uint8_t channel, const uint16_t relativeObject)
{
    return channel * OBJECTS_PER_CHANNEL + relativeObject;
}

/// Flags of the objects the ETS product has: C, T (send), W, C, T, U (status and lock) with the low priority
constexpr uint8_t FLAGS_COMM_TRANS = COMCONF_COMM | COMCONF_TRANS | COMCONF_PRIO_LOW;
constexpr uint8_t FLAGS_WRITE_COMM_TRANS_UPDATE =
        COMCONF_WRITE | COMCONF_COMM | COMCONF_TRANS | COMCONF_UPDATE | COMCONF_PRIO_LOW;

/// The group address object @p objectNumber is linked to in the tests: 5/0/(number + 1)
constexpr uint16_t objectAddress(const uint16_t objectNumber)
{
    return groupAddress(5, 0, objectNumber + 1);
}

/// The object @p number with its flags and value type, linked to the group address objectAddress()
constexpr GroupObjectSetup groupObject(const uint16_t number, const uint8_t flags, const uint8_t type = BIT_1)
{
    return {number, flags, objectAddress(number), type};
}

/// The objects of the logic @p logic as the ETS product has them: the external objects A and B and the output, which
/// has the value type @p outputType
std::vector<GroupObjectSetup> logicObjects(uint8_t logic, uint8_t outputType = BIT_1);

/// The objects 0 to 3 and the lock object 5 of both channels, for inputs that dim on their own
std::vector<GroupObjectSetup> singleDimmingObjects();

/// The objects 0 to 2 and 5 of both channels, for inputs that move blinds on their own; with the objects 3 and 4
/// of the group control "extra long" if @p withGroupControl
std::vector<GroupObjectSetup> singleBlindObjects(bool withGroupControl = false);

/// The objects of two inputs that move blinds as a pair: the objects 0, 1 and 5 of the first channel; with the
/// objects 3 and 4 if @p withGroupControl
std::vector<GroupObjectSetup> pairBlindObjects(bool withGroupControl = false);

/// The objects of two inputs that dim as a pair: the objects 0, 1 and 5 of the first channel
std::vector<GroupObjectSetup> pairDimmingObjects();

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

    /// powerUp(), then the start-up delay passes and the telegrams of the start-up are dropped
    void startUp();

    /// As powerUp(), the telegrams of the start stay observable
    void powerUpKeepingSent();

    /// A new device on the same flash, as after a power failure: the counts in the flash stay, the telegrams sent so
    /// far stay observable
    void restart();

    /// The firmware restarts, as after A_Restart or the end of a download: what it saves before a restart goes into
    /// the flash (BcuDefault::softSystemReset()), then restart()
    void restartFirmware();

    /// Pauses the bus: it is not at rest until the device resumes it
    void pauseBus();

    /// The bus is at rest (Bus::idle())
    [[nodiscard]] bool busIdle() const;

    /// A device opens a connection to the device (T_CONNECT); it ends after TL4_CONNECTION_TIMEOUT_MS without a
    /// telegram
    void openConnection();

    /// true if the pin of @p channel is an output
    [[nodiscard]] bool pinIsOutput(uint8_t channel) const;
    /// true if the pin of @p channel has the pull-up
    [[nodiscard]] bool pinHasPullUp(uint8_t channel) const;
    /// true if the pin of @p channel is at the high level
    [[nodiscard]] bool pinHigh(uint8_t channel) const;
    /// Sets the contact of @p channel: the level of its pin changes at once
    void setContact(uint8_t channel, bool closed);

    /// Closes the contact of @p channel, keeps it closed for @p heldMs milliseconds and opens it again
    void holdKey(uint8_t channel, unsigned heldMs);

    /// Sets the contact of @p channel and lets the debounce time of the default parameters pass
    void moveContact(uint8_t channel, bool closed);

    /// The values of the group write telegrams the device has sent on the group address of an object
    [[nodiscard]] std::vector<unsigned> written(uint16_t objectNumber) const;

    /// The data octets of the group write telegrams the device has sent on the group address of an object, in the order
    /// they go on the bus (the value of a telegram of up to 6 bit is its only octet)
    [[nodiscard]] std::vector<std::vector<uint8_t>> writtenData(uint16_t objectNumber) const;

    /// Changes a parameter of the loaded application in the user EEPROM (a partial download)
    void changeParameter(uint32_t offset, uint8_t value);

    /// The application is not running: the loop for a device without application
    void stopApplication();

    /// Lets @p milliseconds pass in steps of @p stepMs milliseconds, the application runs in every step
    void advance(unsigned milliseconds, unsigned stepMs = 1);

private:
    /// The content of the user EEPROM, which the device keeps over a power-up
    static std::vector<uint8_t> userEepromContent();

    /// After a frame the bus is at rest once 50 bit times have passed, and after Bus::resume() it starts again; the
    /// emulated bus has no timer interrupt for that
    void letBusRest();

    bool busPaused = false; //!< pauseBus() paused it, letBusRest() leaves it alone
};

#endif /* IN2_TEST_DEVICE_H_ */
