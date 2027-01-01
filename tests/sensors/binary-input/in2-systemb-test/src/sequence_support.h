/*
 *  sequence_support.h - Helpers of the tests of the function "Sequence": objects, steps and telegrams with their time.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */
#ifndef IN2_TEST_SEQUENCE_SUPPORT_H_
#define IN2_TEST_SEQUENCE_SUPPORT_H_

#include "in2_device.h"

#include <cstdint>
#include <ostream>
#include <vector>

constexpr uint16_t OBJECT_SEQUENCE_LOCK = OBJECT_LOCK; //!< the objects 0 to 3 of the channel are the steps

/// The step of the time the recorder takes by default: the delays of the tests are a multiple of it
constexpr unsigned SEQUENCE_STEP_MS = 10;

/// A telegram of a sequence: when it was sent, on which object and its data octets
struct SequenceTelegram
{
    unsigned atMs;
    uint16_t object;
    std::vector<uint8_t> data;

    bool operator==(const SequenceTelegram& other) const
    {
        return (atMs == other.atMs) && (object == other.object) && (data == other.data);
    }
};

/// For the messages of the test framework
std::ostream& operator<<(std::ostream& stream, const SequenceTelegram& telegram);

/// The size of the group object a value of the type @p valueType (ValueType) goes to
uint8_t sequenceObjectType(uint8_t valueType);

/// A step that is active: @p value is sent after @p delaySeconds
SequenceStep activeStep(const ValueSetup& value, uint16_t delaySeconds);

/// A step that is not active; @p delaySeconds is what is left in the octets of its delay
SequenceStep inactiveStep(uint16_t delaySeconds = 0);

/// Four steps with four types of value, each with a value of its own
SequenceSetup sampleSequence(uint16_t firstDelay, uint16_t secondDelay, uint16_t thirdDelay, uint16_t fourthDelay);

/// The objects 0 to 3 of @p channel sized for the steps of @p setup, and the lock object 5
void addSequenceObjects(std::vector<GroupObjectSetup>& objects, uint8_t channel, const SequenceSetup& setup);

/// Watches a device that runs: lets time pass in steps and notes every telegram with the time since the start
class SequenceRecorder
{
public:
    /// The time counts from now, the telegrams sent from now on are noted
    explicit SequenceRecorder(In2Device& observedDevice);

    /// Lets @p milliseconds pass in steps of @p stepMs; a telegram gets the time at the end of its step
    void run(unsigned milliseconds, unsigned stepMs = SEQUENCE_STEP_MS);

    /// The telegrams since the start in the order they went on the bus, the object is its number on the device
    [[nodiscard]] const std::vector<SequenceTelegram>& telegrams() const { return noted; }

private:
    In2Device& device;
    size_t seen;
    unsigned elapsedMs = 0;
    std::vector<SequenceTelegram> noted;
};

#endif /* IN2_TEST_SEQUENCE_SUPPORT_H_ */
