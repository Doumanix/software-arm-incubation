/*
 *  in8_device.h - Readable test steps for the in8 scenario catalogue
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef IN8_DEVICE_H_
#define IN8_DEVICE_H_

#include "in8.h"
#include "scenario_device.h"
#include <cstdint>
#include <vector>

/** Number of inputs and communication objects of the Jung 2118 (catalogue section 2, objects of V). */
constexpr unsigned In8Inputs = 8;
constexpr unsigned In8Objects = 24;

/** Group address of object k (catalogue section 3): 3/(k div 8)/(k mod 8 + 1), x.1 at 3/0/n, x.2 at 3/1/n, lock at
 *  3/2/n. */
constexpr uint16_t in8ObjectAddress(unsigned object)
{
    return groupAddress(3, object / 8, object % 8 + 1);
}

/** Object x.1 (switching, short time, value) of input n (catalogue section 2: object c, c = n - 1). */
constexpr unsigned primaryObject(unsigned input)
{
    return input - 1;
}

/** Object x.2 (1 bit), dimming (4 bit) or long time of input n (catalogue section 2: object 8 + c). */
constexpr unsigned secondaryObject(unsigned input)
{
    return 8 + input - 1;
}

/** Lock object of input n (catalogue section 2: object 16 + c). */
constexpr unsigned lockObject(unsigned input)
{
    return 16 + input - 1;
}

// Times of the catalogue, decision F1 (catalogue section 5): nominal time = 130 ms * 2^base * factor, in stage 1 a
// measured time may deviate by 2 % of the nominal time. One place for all scenarios.
constexpr unsigned CatalogBaseStepMs = 130;
constexpr unsigned CatalogTolerancePercent = 2;

/** Nominal time of the catalogue in ms for a time base (0 = 130 ms, each step doubles) and a factor. */
constexpr unsigned catalogTime(unsigned base, unsigned factor)
{
    return (CatalogBaseStepMs << base) * factor;
}

/** True if a measured time lies within the tolerance of F1 around the nominal time. */
bool withinCatalogTolerance(unsigned measuredMs, unsigned nominalMs);

/** Debounce time of all parameter sets: 0x1D2 = 0A, factor * 0.5 ms (catalogue sections 2 and 3, V 161506). */
constexpr unsigned CatalogDebounceMs = 5;

/**
 * @brief EEPROM image of the Jung 2118 application "Universal Eingang 705402" and its group addresses.
 * @details Starts from the default image of the ETS product database (ets2.vd_, SHA-256 65B8BD37...3B27C029,
 *          PROGRAM_ID 160243), sets the values the catalogue gives for all parameter sets (section 3) and the
 *          parameter bytes of the sets. Builds the address and association tables for all 24 objects with the group
 *          addresses of section 3. Inputs are counted from 1 as in the catalogue. The bytes are written as the
 *          catalogue gives them, with the bit positions of section 2.
 */
class In8Config
{
public:
    /** Default image with the values of section 3 for all sets: 0x1D2 = 0A, 0x1D3 = 1E, 0x110 bit 3 = 1,
     *  0x1FE upper half = 0, 0x1D4 = 03, all time bases 0, no input function. */
    In8Config();

    /** Function bytes 0x1CE..0x1D1 (two inputs per byte, odd input in the lower half). */
    In8Config& functions(uint8_t byte1CE, uint8_t byte1CF, uint8_t byte1D0, uint8_t byte1D1);
    /** Parameter bytes P0..P3 of input n at 0x1D5 + 4 * (n - 1). */
    In8Config& input(unsigned input, uint8_t p0, uint8_t p1, uint8_t p2, uint8_t p3);
    /** A single byte of the range 0x1F6..0x1FE (time bases) or 0x1D4 (delay factor), as section 3 gives it. */
    In8Config& byteAt(unsigned address, uint8_t value);
    /** Telegram rate limit (0x110 bit 3: 0 enabled, 1 disabled); the other bits of the byte stay. */
    In8Config& rateLimitEnabled(bool enabled);

    /** Builds the 256 byte image for the EEPROM range 0x100..0x1FF. */
    std::vector<uint8_t> eepromImage() const;

    // Parameter sets of the catalogue, section 3
    static In8Config setA();
    static In8Config setB();
    static In8Config setC();
    static In8Config setD();
    static In8Config setE();
    static In8Config setF();

private:
    unsigned functionOf(unsigned input) const;

    std::vector<uint8_t> image_; //!< 0x100..0x1FF
};

/** Telegrams kept or discarded at the start of an In8Device. */
enum class PowerUpTelegrams
{
    Discard, //!< the scenario starts after the power-up, the clock starts at the end of the power-up
    Keep     //!< the power-up telegrams stay observable, the clock starts at the begin of the power-up
};

/** State of the inputs at the begin of the power-up and one change of an input during the power-up delay. */
struct PowerUpInputs
{
    unsigned highMask = 0;   //!< bit n - 1 set: input n is 1 already at the begin of the power-up
    unsigned changeInput = 0; //!< input that changes during the power-up delay, 0 = none
    unsigned changeAtMs = 0;  //!< time of the change after the begin of the power-up
};

/**
 * @brief The in8 application on the host: inputs and group telegrams in, sent telegrams with their times out.
 * @details Builds on In8TestFixture and ScenarioDevice of tests/common. One instance per scenario. Time only passes in
 *          runFor() and runUntil(), in steps of 1 ms, so every sent telegram gets the time it was sent at. The clock
 *          counts from the begin of the power-up (PowerUpTelegrams::Keep) or from the end of it (Discard), until
 *          resetClock(). The steps use the group addresses of the catalogue (section 3).
 */
class In8Device : public ScenarioDevice
{
public:
    explicit In8Device(const In8Config& config, PowerUpTelegrams telegrams = PowerUpTelegrams::Discard,
                       const PowerUpInputs& inputs = PowerUpInputs());

    // --- steps ---
    /** Input n changes and stays; returns when the edge is valid after the debounce time (time 0 of the catalogue). */
    void setInput(unsigned input, bool value);
    /** Input n changes, without waiting for the debounce time (for the debouncing scenarios). */
    void setInputPin(unsigned input, bool value);
    /** Input n changes so that the edge is valid at the given clock time. */
    void edgeAt(unsigned input, bool value, unsigned clockMs);
    /** Object k receives a group write telegram with a 1 bit value on its group address. */
    void receiveObject(unsigned object, unsigned value);
    /** Lets the time pass in steps of 1 ms. */
    void runFor(unsigned milliseconds);
    /** Lets the time pass until the clock shows the given time. */
    void runUntil(unsigned clockMs);
    /** The clock shows 0 from now on. */
    void resetClock();

    // --- observations ---
    /** Time on the clock. */
    unsigned clock() const;
    /** Values of the group write telegrams sent on the address of object k since the last clearSent(). */
    std::vector<unsigned> sentOn(unsigned object) const;
    /** Clock times of these telegrams; resetClock() also moves the times of the telegrams sent before. */
    std::vector<unsigned> sentTimesOn(unsigned object) const;
    /** Number of all telegrams sent on the addresses of objects first..last since the last clearSent(). */
    size_t sentCountOn(unsigned firstObject, unsigned lastObject) const;
    /** Clock time of the first telegram sent since the last clearSent(); the case fails if there is none. */
    unsigned firstSentTime() const;
    /** Forgets the sent telegrams and their times. */
    void clearSent();

private:
    void stampSent();

    In8TestFixture fixture_;
    unsigned clockStart_;
    std::vector<unsigned> sentTimes_; //!< system time of each telegram in sentTelegrams()
};

#endif /* IN8_DEVICE_H_ */
