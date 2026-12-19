/*
 *  out8_device.h - Readable test steps for the out8 scenario catalogue
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef OUT8_DEVICE_H_
#define OUT8_DEVICE_H_

#include "out8.h"
#include "scenario_device.h"
#include "eeprom_image.h"
#include <cstdint>
#include <vector>

constexpr uint8_t OUT8_OUTPUTS = 8;            //!< outputs and switching objects of the Jung 2138.10
constexpr uint8_t OUT8_ADDITIONAL_OBJECTS = 4; //!< additional objects (logic, lock or forced positioning)

/** Group addresses of the scenarios: switching n = 1/0/n, additional object k = 1/0/(9+k), feedback n =
 *  1/0/(20+n), central address 1/0/30. */
constexpr uint16_t catalogueSwitchingAddress(unsigned output)
{
    return groupAddress(1, 0, output);
}
constexpr uint16_t catalogueAdditionalAddress(unsigned object)
{
    return groupAddress(1, 0, 9 + object);
}
constexpr uint16_t feedbackAddress(unsigned output)
{
    return groupAddress(1, 0, 20 + output);
}
constexpr uint16_t centralAddress()
{
    return groupAddress(1, 0, 30);
}

/** Function of an additional object (EEPROM 0x1ED). */
enum class AdditionalFunction : uint8_t
{
    Logic = 0,
    Lock = 1,
    ForcedPositioning = 2
};

/** Kind of logic (EEPROM 0x1EE). */
enum class LogicKind : uint8_t
{
    Or = 1,
    And = 2,
    AndWithRecirculation = 3
};

/** Action at begin or end of a lock (EEPROM 0x1EF, 0x1F0). */
enum class LockAction : uint8_t
{
    NoChange = 0,
    SwitchOff = 1,
    SwitchOn = 2
};

/** Reaction of the contact after bus power return or failure (EEPROM 0x1F4..0x1F7). */
enum class PowerReaction : uint8_t
{
    LastValue = 0,
    Open = 1,
    Close = 2
};

/**
 * @brief EEPROM image of the Jung 2138.10 application "Schalten RM, VK, ZF 206001" and its group addresses.
 * @details Starts from the default image of the ETS product database (ets2.vd_, SHA-256 C6EE38BC...0C20BD),
 *          overlays the parameter locations used by the scenarios and builds the address, association
 *          and communication object tables for the group addresses of the scenarios. Outputs and additional
 *          objects are counted from 1 as in the documentation.
 */
class Out8Config
{
public:
    /** Default parameters: all outputs closers, feedback not inverted, no time functions, no additional functions,
     *  every contact opens after bus voltage return (the value the ETS downloads, not the 0 of the default image). */
    Out8Config();

    Out8Config& opener(unsigned output);
    Out8Config& feedbackInverted(unsigned output);
    Out8Config& noFeedback(unsigned output);
    /** Additional switching address for an output, e.g. 1/0/3 for output 4 (set A). */
    Out8Config& alsoSwitchedBy(unsigned output, uint16_t address);
    /** All eight switching objects also listen to the central address 1/0/30 (set A). */
    Out8Config& centralAddressForAll();

    Out8Config& onDelay(unsigned output, unsigned factor, unsigned base = 0);
    Out8Config& offDelay(unsigned output, unsigned factor, unsigned base = 0);
    /** Timed function (staircase): optional on delay, duration = factor * base. */
    Out8Config& timedFunction(unsigned output, unsigned onFactor, unsigned offFactor, bool ignoreOff);

    Out8Config& logic(unsigned object, unsigned output, LogicKind kind);
    Out8Config& lock(unsigned object, unsigned output, LockAction atBegin, LockAction atEnd, bool lockedIsOne);
    Out8Config& forcedPositioning(unsigned object, unsigned output);

    Out8Config& reactionAfterReturn(unsigned output, PowerReaction reaction);
    Out8Config& reactionOnFailure(unsigned output, PowerReaction reaction);

    /** Builds the 256 byte image for the EEPROM range 0x100..0x1FF. */
    std::vector<uint8_t> eepromImage() const;

    // Parameter sets of the scenarios
    static Out8Config setA();
    static Out8Config setB();
    static Out8Config setC();
    static Out8Config setC2();
    static Out8Config setC3();
    static Out8Config setC4();
    static Out8Config setC5();
    static Out8Config setC6();
    static Out8Config setD();
    static Out8Config setD2();

private:
    void setBit(unsigned address, unsigned bit, bool value);
    void setField(unsigned address, unsigned shift, unsigned mask, unsigned value);
    void setTimeBase(unsigned output, unsigned base);

    std::vector<uint8_t> image;                     //!< 0x100..0x1FF
    bool feedbackPresent[OUT8_OUTPUTS];
    bool central;
    std::vector<std::pair<uint16_t, unsigned>> extraAssociations; //!< group address, output
    bool forced[OUT8_ADDITIONAL_OBJECTS];
};

/**
 * @brief The out8 application on the host: telegrams in, outputs and sent feedback out.
 * @details Builds on Out8TestFixture and ScenarioDevice of tests/common. One instance per scenario. Time only
 *          passes in advanceTime(); the application cycle runs after every step until nothing more is sent.
 *          receiveRead(), advanceTime(), sentCount() and clearSent() come from ScenarioDevice.
 *          With an Out8Config the steps use the group addresses of the scenarios, with an image read
 *          from a device those of its address and association tables.
 */
class Out8Device : public ScenarioDevice
{
public:
    explicit Out8Device(const Out8Config& config);
    /** Runs the application on an EEPROM image 0x100..0x1FF read after an ETS download, e.g. images/setB.eep.txt. */
    explicit Out8Device(const EepromImage& etsImage);
    /** Releases every lock object, as the fixture of the next case requires. */
    ~Out8Device();

    // --- steps ---
    /** Switching object of an output receives a value. */
    void receiveSwitching(unsigned output, unsigned value);
    /** Additional object (1..4) receives a value: logic input, lock object or forced positioning (2 bit). */
    void receiveAdditional(unsigned object, unsigned value);
    /** A group write telegram with the given 1 bit value on any group address. */
    void receiveOn(uint16_t address, unsigned value);
    /** Bus power fails and returns: application stops, the relay state is kept, the application starts again. */
    void restartAfterPowerLoss();
    /** As restartAfterPowerLoss(), but the telegrams sent while the application starts again stay observable. */
    void restartAfterPowerLossKeepingSent();

    // --- observations ---
    /** Contact of the output is closed (pin of the relay driver high). */
    bool contactClosed(unsigned output) const;
    /** Switching state of the output as the catalogue means "on": the contact is closed, for an opener it is open. */
    bool on(unsigned output) const;
    /** Bit n-1 is set when output n is on. */
    unsigned onMask() const;
    /** Values of the group write telegrams sent on the feedback address of an output since the last clearSent(). */
    std::vector<unsigned> sentFeedback(unsigned output) const;
    /** Number of group response telegrams sent on the group address since the last clearSent(). */
    size_t sentResponses(uint16_t address) const;

private:
    void restart();

    Out8TestFixture fixture;
    std::vector<uint8_t> image;
    uint16_t switchingAddresses[OUT8_OUTPUTS];             //!< group address of switching object n at n - 1
    uint16_t additionalAddresses[OUT8_ADDITIONAL_OBJECTS]; //!< group address of additional object k at k - 1
    uint16_t feedbackAddresses[OUT8_OUTPUTS];              //!< group address of feedback object n at n - 1
};

#endif /* OUT8_DEVICE_H_ */
