/*
 *  in16_device.h - Readable test steps for the in16 scenario catalogue
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef IN16_DEVICE_H_
#define IN16_DEVICE_H_

#include "in16.h"
#include "eeprom_image.h"
#include "scenario_device.h"
#include <cstddef>
#include <cstdint>
#include <vector>

/** Channels A to P of the BE-16000.01 (catalogue section 1, config.h:42). */
constexpr unsigned In16Channels = 16;
/** Objects 5c to 5c + 4 of the 16 channels and 80 to 91 of the four logic blocks (catalogue section 3.1). */
constexpr unsigned In16Objects = 92;

// Times of the catalogue (sections 2 and 3.2) and the tolerance of decision F1 (section 5): nominal time = parameter
// value, stage 1 +-2 %, at least +-2 ms. One place for all scenarios.
constexpr unsigned CatalogTolerancePercent = 2;
constexpr unsigned CatalogMinToleranceMs = 2;
constexpr unsigned CatalogDebounceMs = 30;      //!< 0x4574 = 001E in all sets
constexpr unsigned CatalogLongPressMs = 1000;   //!< T_L, 0x4576 = 03E8 in all sets
constexpr unsigned CatalogShortHoldMs = 300;    //!< "kurz" (section 2)
constexpr unsigned CatalogLongHoldMs = 2000;    //!< "lang" (section 2)
constexpr unsigned CatalogStartupMs = 1000;     //!< device start-up time 0x48DE = 0001, sets A to F
constexpr unsigned CatalogStartupSetGMs = 5000; //!< 0x48DE = 0005, set G
constexpr unsigned CatalogCycleMs = 10000;      //!< K+0x1E = 000A s, set A channel F, set G channel H
constexpr unsigned CatalogDelayMs = 5000;       //!< K+0x1E = 0005 s, set A channels G and H
constexpr unsigned CatalogDimRepeatMs = 500;    //!< K+0x1E = 01F4 ms, set C channel F

/** True if a measured time lies within the tolerance of F1 around the nominal time. */
bool withinCatalogTolerance(unsigned measuredMs, unsigned nominalMs);

/** The 4 data bytes of a counter value, DPT 12.001 big-endian (decision F18). */
std::vector<uint8_t> counterData(uint32_t value);

/** The EEPROM image images/set<X>.eep.txt of set A to G of the catalogue. */
EepromImage loadSetImage(char set);

/**
 * @brief Address of the config byte (flags) of object k in the object table of a MASK0701 image of the catalogue.
 * @details As ComObjectsBCU2::objectConfig() reads it (sblib/src/eib/com_objectsBCU2.cpp:87-95): the system field
 *          0x3f7c holds the address of the object table (commsTabAddrOffset 0x37c of the BCU2 moved down by 0x300,
 *          sblib/inc/sblib/eib/userEepromBCU2.h:239, userEepromMASK0701.h:40), 2 bytes with the low byte first
 *          (UserEeprom::field16(), sblib/src/eib/userEeprom.cpp:234). The table holds 1 octet number of objects, 2
 *          octets pointer to the RAM flags and then 4 octets per object: data pointer (2), config byte, type
 *          (entryOffset(), com_objectsBCU2.cpp:17; ComConfigBCU2, sblib/inc/sblib/eib/typesBCU2.h:18).
 */
unsigned objectConfigAddress(const EepromImage& image, unsigned object);

/** Telegrams kept or discarded at the start of an In16Device. */
enum class PowerUpTelegrams
{
    Discard, //!< the scenario starts after the power-up, the clock starts at the end of the start-up time
    Keep     //!< the power-up telegrams stay observable, the clock starts at the begin of the power-up
};

/** State of the inputs at the begin of the power-up and one change of an input during the start-up time. */
struct PowerUpInputs
{
    unsigned highMask = 0;  //!< bit c set: channel c (A = 0) is 1 already at the begin of the power-up
    char changeChannel = 0; //!< channel that changes during the start-up time, 0 = none
    unsigned changeAtMs = 0; //!< time of the change after the begin of the power-up
};

/**
 * @brief The in16 application on the host with an EEPROM image of the ETS: inputs and group telegrams in, sent
 *        telegrams with their times out.
 * @details Loads images/set<X>.eep.txt (sets A to G of the catalogue, read after the ETS download) and starts the
 *          application on it with ScenarioDevice of tests/common. The group addresses come from the image
 *          (mask0701GroupAddressOfObject()); the ETS project links object k of set X to 5/x/(k+1). One instance per
 *          scenario. Time only passes in runFor() and runUntil(), in steps of 1 ms, so every sent telegram gets the
 *          time it was sent at. The clock counts from the begin of the power-up (PowerUpTelegrams::Keep) or from the
 *          end of the start-up time (Discard), until resetClock(). Channels are named 'A' to 'P', objects are
 *          numbered as in catalogue section 3.1.
 */
class In16Device : public ScenarioDevice
{
public:
    explicit In16Device(char set, PowerUpTelegrams telegrams = PowerUpTelegrams::Discard,
                        const PowerUpInputs& inputs = PowerUpInputs());
    /** As above, with an image changed by the test, e.g. the flags of an object. */
    explicit In16Device(const EepromImage& setImage, PowerUpTelegrams telegrams = PowerUpTelegrams::Discard,
                        const PowerUpInputs& inputs = PowerUpInputs());

    // --- steps ---
    /** Channel changes and stays; returns when the edge is valid after the debounce time (time 0 of the catalogue). */
    void setInput(char channel, bool value);
    /** Channel changes, without waiting for the debounce time (for the debouncing scenarios). */
    void setInputPin(char channel, bool value);
    /** Channel changes so that the edge is valid at the given clock time. */
    void edgeAt(char channel, bool value, unsigned clockMs);
    /** Rising edge now, falling edge valid holdMs later; returns at the falling edge. */
    void press(char channel, unsigned holdMs);
    /** Object k receives a group write telegram with a 6 bit value on its group address. */
    void receiveObject(unsigned object, unsigned value);
    /** Object k receives a group response with a 6 bit value on its group address, e.g. the answer to a query. */
    void receiveObjectResponse(unsigned object, unsigned value);
    /** A group read request arrives on the group address of object k. */
    void readObject(unsigned object);
    /** Lets the time pass in steps of 1 ms. */
    void runFor(unsigned milliseconds);
    /** Lets the time pass until the clock shows the given time. */
    void runUntil(unsigned clockMs);
    /** The clock shows 0 from now on. */
    void resetClock();

    // --- observations ---
    /** Time on the clock. */
    unsigned clock() const;
    /** Group address of object k in the image; the case fails if the object has none. */
    uint16_t addressOf(unsigned object) const;
    /** Values (6 bit value or first data byte) of the group writes on the address of object k. */
    std::vector<unsigned> sentOn(unsigned object) const;
    /** Data bytes of these group writes, e.g. the 4 bytes of a counter. */
    std::vector<std::vector<uint8_t>> sentDataOn(unsigned object) const;
    /** Clock times of these group writes; resetClock() also moves the times of the telegrams sent before. */
    std::vector<unsigned> sentTimesOn(unsigned object) const;
    /** Number of the group read requests the device has sent on the address of object k. */
    size_t readRequestsOn(unsigned object) const;
    /** Number of all group read requests the device has sent. */
    size_t readRequests() const;
    /** Value of object k in the device (ComObjects::objectRead()). */
    unsigned objectValue(unsigned object) const;
    /** Values of the group responses on the address of object k. */
    std::vector<unsigned> responsesOn(unsigned object) const;
    /** Clock times of all sent telegrams, in sending order. */
    std::vector<unsigned> sentTimes() const;
    /** Forgets the sent telegrams and their times. */
    void clearSent();

private:
    void stampSent();

    In16TestFixture fixture;
    EepromImage image;
    unsigned clockStart;
    std::vector<unsigned> times; //!< system time of each telegram in sentTelegrams()
};

#endif /* IN16_DEVICE_H_ */
