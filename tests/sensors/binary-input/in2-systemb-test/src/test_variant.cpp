/*
 *  test_variant.cpp - The devices with more than two inputs: number and position of the channels, the limits and the
 *                     memory. The functions themselves are tested in the suite of the two input device.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "in2_device.h"
#include "in2_fixture.h"

#include <sblib/eib/property_types.h>
#include <sblib/eibSYSTEMB.h>

#include <catch.hpp> // If possible, include catch.hpp as last header

extern SYSTEMB bcu;

namespace
{
    constexpr unsigned SETTLE_MS = 10000;
    constexpr unsigned SLOW_STEP_MS = 1000;
    constexpr unsigned MS_PER_SECOND = 1000;
    constexpr unsigned SHORT_KEYPRESS_MS = 100;
    constexpr unsigned LONG_KEYPRESS_MS = 600;
    constexpr uint8_t READ_STATUS_AT_START = 0x02; //!< bit 6 of the octet at offset 2004

    constexpr unsigned ON = 1;
    constexpr unsigned OFF = 0;
    constexpr unsigned LOCKED = 1;
    constexpr unsigned RELEASED = 0;
    constexpr unsigned UP = 0;
    constexpr unsigned DOWN = 1;

    /// The device object has the index 0
    constexpr uint8_t DEVICE_OBJECT = 0;

    /// The first five octets of the hardware type in the product database: manufacturer 0083h, 0000h, 04h
    constexpr uint8_t HARDWARE_TYPE_COMMON[] = {0x00, 0x83, 0x00, 0x00, 0x04};

    // The device types of the product the ETS writes at the offset 2006: three are devices with flush mounting
    constexpr uint8_t DEVICE_TYPE_NONE = 0;
    constexpr uint8_t DEVICE_TYPE_DIN_RAIL = 4; //!< the first of the devices for the DIN rail
    constexpr uint8_t DEVICE_TYPE_LAST_FLUSH = 3;

    /// The last channel, the first channel of the last pair and the channel before it, which is no pair with it
    constexpr uint8_t LAST_CHANNEL = CHANNELS - 1;
    constexpr uint8_t LAST_PAIR = CHANNELS - 2;
    constexpr uint8_t BEFORE_LAST_PAIR = LAST_PAIR - 1;

    constexpr uint16_t OBJECT_COUNT = CHANNELS * OBJECTS_PER_CHANNEL;

    using Values = std::vector<unsigned>;

    /// The function of a pair of inputs
    enum class Kind : uint8_t
    {
        Dimming,
        Blinds,
        Switching
    };

    // "Switch" as a pair, the octets of the first and of the second input (main type 0)
    constexpr uint8_t MAIN_TYPE_SWITCH = 0;
    constexpr uint8_t SUB_TYPE_PAIR_FIRST = 25;
    constexpr uint8_t SUB_TYPE_PAIR_SECOND = 26;
    constexpr uint8_t TRIGGER_CLOSING_OCTET = 1;
    constexpr uint8_t CODE_OFF = 0;
    constexpr uint8_t CODE_ON = 1;

    /// The hardware type the ETS compares before the download (LdCtrlCompareProp of the product database): the first
    /// five octets are the same in every variant, the last one is that of the variant
    std::vector<uint8_t> expectedHardwareType()
    {
        std::vector<uint8_t> type(HARDWARE_TYPE_COMMON, HARDWARE_TYPE_COMMON + sizeof(HARDWARE_TYPE_COMMON));
        type.push_back(VARIANT_HARDWARE_TYPE_LAST_OCTET);
        return type;
    }

    void appendObject(std::vector<GroupObjectSetup>& objects, const uint8_t channel, const uint16_t relative,
                      const uint8_t flags, const uint8_t type = BIT_1)
    {
        objects.push_back(groupObject(channelObject(channel, relative), flags, type));
    }

    /// The objects of all channels for switching and toggling: the object, the status, the additional and the lock
    std::vector<GroupObjectSetup> switchingObjects()
    {
        std::vector<GroupObjectSetup> objects;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            appendObject(objects, channel, OBJECT_SWITCH, FLAGS_COMM_TRANS);
            appendObject(objects, channel, OBJECT_STATUS, FLAGS_WRITE_COMM_TRANS_UPDATE);
            appendObject(objects, channel, OBJECT_ADDITIONAL, FLAGS_COMM_TRANS);
            appendObject(objects, channel, OBJECT_LOCK, FLAGS_WRITE_COMM_TRANS_UPDATE);
        }
        return objects;
    }

    /// The objects of the first channel of a pair
    std::vector<GroupObjectSetup> pairObjects(const uint8_t first, const Kind kind)
    {
        std::vector<GroupObjectSetup> objects;
        appendObject(objects, first, OBJECT_SWITCH, FLAGS_COMM_TRANS);
        if (kind == Kind::Dimming)
        {
            appendObject(objects, first, OBJECT_DIM_COMMAND, FLAGS_COMM_TRANS, BIT_4);
        }
        else if (kind == Kind::Blinds)
        {
            appendObject(objects, first, OBJECT_BLIND_STEP, FLAGS_COMM_TRANS);
        }
        else
        {
            appendObject(objects, first, OBJECT_ADDITIONAL, FLAGS_COMM_TRANS);
        }
        appendObject(objects, first, OBJECT_LOCK, FLAGS_WRITE_COMM_TRANS_UPDATE);
        return objects;
    }

    /// The octets of a pair: @p first is the channel of the first input, @p second that of the second input
    void setPair(ParameterImage& image, const uint8_t first, const uint8_t second, const Kind kind)
    {
        if (kind == Kind::Dimming)
        {
            image.setDimming(first, DimInput::PairBrighter);
            image.setDimming(second, DimInput::PairDarker);
        }
        else if (kind == Kind::Blinds)
        {
            image.setBlinds(first, BlindSubType::PAIR_SHORT_STEP_UP);
            image.setBlinds(second, BlindSubType::PAIR_SHORT_STEP_DOWN);
        }
        else
        {
            image.setChannelOctet(first, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
            image.setChannelOctet(second, ChannelOffset::MAIN_TYPE, MAIN_TYPE_SWITCH);
            image.setChannelOctet(first, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_FIRST);
            image.setChannelOctet(second, ChannelOffset::SUB_TYPE, SUB_TYPE_PAIR_SECOND);
            image.setChannelOctet(first, ChannelOffset::TRIGGER, TRIGGER_CLOSING_OCTET);
            image.setChannelOctet(first, ChannelOffset::VALUE_TYPE, CODE_ON);
            image.setChannelOctet(first, ChannelOffset::SECOND_VALUE_TYPE, CODE_OFF);
        }
    }

    /// The object a short keypress of a pair of the first channel @p first sends on, and what the keys send
    uint16_t shortObject(const uint8_t first, const Kind kind)
    {
        if (kind == Kind::Blinds)
        {
            return channelObject(first, OBJECT_BLIND_STEP);
        }
        return channelObject(first, OBJECT_SWITCH);
    }

    /// What the first and then the second input send with a short keypress
    Values shortValues(const Kind kind)
    {
        if (kind == Kind::Blinds)
        {
            return {UP, DOWN};
        }
        return {ON, OFF};
    }

    void lock(In2Device& device, const uint8_t channel, const unsigned value)
    {
        device.receiveWrite(objectAddress(channelObject(channel, OBJECT_LOCK)), value);
    }

    /// The switching of each channel: when the contact changes and what is sent, no channel is like another one
    struct ChannelSetting
    {
        Trigger when;
        bool value;
        AdditionalObject additional;
    };

    constexpr ChannelSetting CHANNEL_SETTINGS[] = {
            {Trigger::Closing, true, AdditionalObject::None},
            {Trigger::Closing, false, AdditionalObject::None},
            {Trigger::Opening, true, AdditionalObject::None},
            {Trigger::Opening, false, AdditionalObject::None},
            {Trigger::Closing, true, AdditionalObject::Inverted},
            {Trigger::Opening, false, AdditionalObject::SameValue}};
    static_assert(std::size(CHANNEL_SETTINGS) >= CHANNELS, "a setting for every channel");

    /// The image with the switching of every channel as in CHANNEL_SETTINGS
    ParameterImage switchingImage()
    {
        ParameterImage image;
        for (uint8_t channel = 0; channel < CHANNELS; channel++)
        {
            const ChannelSetting& setting = CHANNEL_SETTINGS[channel];
            image.setSwitch(channel, setting.when, setting.value, setting.additional);
        }
        return image;
    }

    /// The values of the other device types, the device types 0 and 4 and the types of the other variants
    std::vector<uint8_t> otherDeviceTypes()
    {
        std::vector<uint8_t> types = {DEVICE_TYPE_NONE, DEVICE_TYPE_DIN_RAIL};
        for (uint8_t type = 1; type <= DEVICE_TYPE_LAST_FLUSH; type++)
        {
            if (type != VARIANT_DEVICE_TYPE)
            {
                types.push_back(type);
            }
        }
        return types;
    }

    /// The objects and the addresses of a device with every channel object and the object "In operation"
    std::vector<GroupObjectSetup> allObjects()
    {
        std::vector<GroupObjectSetup> objects;
        for (uint16_t number = 0; number < OBJECT_COUNT; number++)
        {
            objects.push_back(groupObject(number, FLAGS_WRITE_COMM_TRANS_UPDATE));
        }
        objects.push_back(groupObject(OBJECT_IN_OPERATION, FLAGS_READ_COMM_TRANS));
        return objects;
    }

    /// The octets the tables and the parameters take in the user EEPROM for @p addresses group addresses
    constexpr uint32_t allocatedOctets(const uint32_t addresses)
    {
        return tableOctets(addresses) + ParameterOffset::SEGMENT_SIZE;
    }

    constexpr uint32_t CAPACITY = UserEepromSYSTEMB::ALLOCATION_END - UserEepromSYSTEMB::ALLOCATION_START;

    /// The result of the calculation in the README, section Memory
    constexpr uint32_t EXPECTED_MAX_ADDRESSES = 83;

    /// The most addresses that fit into the allocation range of the user EEPROM
    constexpr uint32_t maxAddresses()
    {
        uint32_t addresses = 0;
        while (allocatedOctets(addresses + 1) <= CAPACITY)
        {
            addresses++;
        }
        return addresses;
    }

    /// @p count objects with one address each, the last one is "In operation"
    std::vector<GroupObjectSetup> objectsWithAddresses(const uint32_t count)
    {
        std::vector<GroupObjectSetup> objects;
        for (uint32_t number = 0; number + 1 < count; number++)
        {
            objects.push_back(groupObject(static_cast<uint16_t>(number), FLAGS_WRITE_COMM_TRANS_UPDATE));
        }
        objects.push_back(groupObject(OBJECT_IN_OPERATION, FLAGS_READ_COMM_TRANS));
        return objects;
    }

    Values inOperation(const In2Device& device)
    {
        return device.sentValues(objectAddress(OBJECT_IN_OPERATION), APCI_GROUP_VALUE_WRITE_PDU);
    }
} // namespace

TEST_CASE_METHOD(In2TestFixture, "Variant: In operation is sent and every input switches its own object", "[variant]")
{
    In2Device device;
    std::vector<GroupObjectSetup> objects = switchingObjects();
    objects.push_back(groupObject(OBJECT_IN_OPERATION, FLAGS_READ_COMM_TRANS));
    device.download(switchingImage(), objects);
    device.powerUp();
    device.advance(DEFAULT_STARTUP_DELAY_S * MS_PER_SECOND - 1);
    CHECK(device.sentCount() == 0);
    device.advance(1);
    CHECK(inOperation(device) == Values{1});
    device.clearSent();

    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        const ChannelSetting& setting = CHANNEL_SETTINGS[channel];
        device.moveContact(channel, true);
        device.moveContact(channel, false);

        INFO("channel " << static_cast<unsigned>(channel));
        CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{setting.value});
        size_t sent = 1;
        if (setting.additional != AdditionalObject::None)
        {
            bool additional = setting.value;
            if (setting.additional == AdditionalObject::Inverted)
            {
                additional = !setting.value;
            }
            CHECK(device.written(channelObject(channel, OBJECT_ADDITIONAL)) == Values{additional});
            sent++;
        }
        CHECK(device.sentCount() == sent); // nothing on the objects of the other channels
        device.clearSent();
    }
}

TEST_CASE_METHOD(In2TestFixture, "Variant: The hardware type is read like the ETS reads it", "[variant]")
{
    In2Device device;
    readPropertyLikeEts(bcu, DEVICE_OBJECT, PID_HARDWARE_TYPE, expectedHardwareType());
}

TEST_CASE_METHOD(In2TestFixture, "Variant: Nothing is sent for the device type of another device", "[variant]")
{
    const uint8_t type = GENERATE(from_range(otherDeviceTypes()));
    ParameterImage image = switchingImage();
    image.setOctet(ParameterOffset::DEVICE_TYPE, type);
    In2Device device;
    device.download(image, switchingObjects());
    device.powerUp();
    device.advance(SETTLE_MS, SLOW_STEP_MS);
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        device.holdKey(channel, SHORT_KEYPRESS_MS);
    }
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Variant: The last pair works as a pair", "[variant]")
{
    const Kind kind = GENERATE(Kind::Dimming, Kind::Blinds, Kind::Switching);
    ParameterImage image;
    setPair(image, LAST_PAIR, LAST_CHANNEL, kind);
    In2Device device;
    device.download(image, pairObjects(LAST_PAIR, kind));
    device.startUp();

    device.holdKey(LAST_PAIR, SHORT_KEYPRESS_MS);
    device.holdKey(LAST_CHANNEL, SHORT_KEYPRESS_MS);
    CHECK(device.written(shortObject(LAST_PAIR, kind)) == shortValues(kind));
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Variant: Dimming with steps works on the last input", "[dimming]")
{
    constexpr uint8_t MAIN_TYPE_STEPS = 5;
    constexpr uint8_t SUB_TYPE_STEPS = 1;
    constexpr uint32_t STEP_OFFSET = 4;
    constexpr uint32_t UPPER_LIMIT_OFFSET = 16;
    constexpr uint32_t OBJECT_TYPE_OFFSET = 33;
    constexpr uint8_t TYPE_ONE_OCTET = 2;
    constexpr uint8_t STEP = 100;
    constexpr uint8_t UPPER_LIMIT = 255;
    constexpr uint16_t OBJECT_STEPS_VALUE = 4;
    constexpr uint16_t OBJECT_STEPS_STATUS = 3;

    ParameterImage image;
    image.setChannelOctet(LAST_CHANNEL, ChannelOffset::MAIN_TYPE, MAIN_TYPE_STEPS);
    image.setChannelOctet(LAST_CHANNEL, ChannelOffset::SUB_TYPE, SUB_TYPE_STEPS);
    image.setChannelOctet(LAST_CHANNEL, STEP_OFFSET, STEP);
    image.setChannelOctet(LAST_CHANNEL, UPPER_LIMIT_OFFSET, UPPER_LIMIT);
    image.setChannelOctet(LAST_CHANNEL, OBJECT_TYPE_OFFSET, TYPE_ONE_OCTET);
    std::vector<GroupObjectSetup> objects;
    appendObject(objects, LAST_CHANNEL, OBJECT_STEPS_STATUS, FLAGS_WRITE_COMM_TRANS_UPDATE, BYTE_1);
    appendObject(objects, LAST_CHANNEL, OBJECT_STEPS_VALUE, FLAGS_COMM_TRANS, BYTE_1);
    In2Device device;
    device.download(image, objects);
    device.startUp();

    for (uint8_t channel = 0; channel < LAST_CHANNEL; channel++)
    {
        device.holdKey(channel, LONG_KEYPRESS_MS);
    }
    CHECK(device.sentCount() == 0);
    device.holdKey(LAST_CHANNEL, SHORT_KEYPRESS_MS);
    device.holdKey(LAST_CHANNEL, LONG_KEYPRESS_MS);
    CHECK(device.written(channelObject(LAST_CHANNEL, OBJECT_STEPS_VALUE)) == Values{UPPER_LIMIT, UPPER_LIMIT - STEP});
    CHECK(device.sentCount() == 2);
}

TEST_CASE_METHOD(In2TestFixture, "Variant: Two inputs that are no pair stay silent", "[variant]")
{
    const Kind kind = GENERATE(Kind::Dimming, Kind::Blinds, Kind::Switching);
    ParameterImage image;
    setPair(image, BEFORE_LAST_PAIR, LAST_PAIR, kind);
    std::vector<GroupObjectSetup> objects = pairObjects(BEFORE_LAST_PAIR, kind);
    const std::vector<GroupObjectSetup> secondObjects = pairObjects(LAST_PAIR, kind);
    objects.insert(objects.end(), secondObjects.begin(), secondObjects.end());
    In2Device device;
    device.download(image, objects);
    device.startUp();

    device.holdKey(BEFORE_LAST_PAIR, SHORT_KEYPRESS_MS);
    device.holdKey(LAST_PAIR, SHORT_KEYPRESS_MS);
    device.holdKey(BEFORE_LAST_PAIR, LONG_KEYPRESS_MS);
    device.holdKey(LAST_PAIR, LONG_KEYPRESS_MS);
    CHECK(device.sentCount() == 0);
}

TEST_CASE_METHOD(In2TestFixture, "Variant: The lock of the last input locks only this input", "[variant]")
{
    ParameterImage image = switchingImage();
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        image.setSwitch(channel, Trigger::Closing, true);
        image.setLock(channel, LockBehaviour::NoAction);
    }
    In2Device device;
    device.download(image, switchingObjects());
    device.startUp();

    lock(device, LAST_CHANNEL, LOCKED);
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        device.moveContact(channel, true);
        device.moveContact(channel, false);
    }
    for (uint8_t channel = 0; channel < LAST_CHANNEL; channel++)
    {
        CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{ON});
    }
    CHECK(device.written(channelObject(LAST_CHANNEL, OBJECT_SWITCH)).empty());

    lock(device, LAST_CHANNEL, RELEASED);
    device.moveContact(LAST_CHANNEL, true);
    CHECK(device.written(channelObject(LAST_CHANNEL, OBJECT_SWITCH)) == Values{ON});
}

TEST_CASE_METHOD(In2TestFixture, "Variant: The lock of the last pair locks both inputs and no other one", "[variant]")
{
    ParameterImage image;
    std::vector<GroupObjectSetup> objects = pairObjects(LAST_PAIR, Kind::Dimming);
    for (uint8_t channel = 0; channel < LAST_PAIR; channel++)
    {
        image.setSwitch(channel, Trigger::Closing, true);
        image.setLock(channel, LockBehaviour::NoAction);
        appendObject(objects, channel, OBJECT_SWITCH, FLAGS_COMM_TRANS);
        appendObject(objects, channel, OBJECT_LOCK, FLAGS_WRITE_COMM_TRANS_UPDATE);
    }
    setPair(image, LAST_PAIR, LAST_CHANNEL, Kind::Dimming);
    In2Device device;
    device.download(image, objects);
    device.startUp();

    lock(device, LAST_PAIR, LOCKED);
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        device.holdKey(channel, SHORT_KEYPRESS_MS);
    }
    for (uint8_t channel = 0; channel < LAST_PAIR; channel++)
    {
        CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{ON});
    }
    CHECK(device.written(channelObject(LAST_PAIR, OBJECT_SWITCH)).empty());
    CHECK(device.sentCount() == LAST_PAIR);

    lock(device, LAST_PAIR, RELEASED);
    device.holdKey(LAST_CHANNEL, SHORT_KEYPRESS_MS);
    CHECK(device.written(channelObject(LAST_PAIR, OBJECT_SWITCH)) == Values{OFF});
}

TEST_CASE_METHOD(In2TestFixture, "Variant: One function per pair of inputs, operated at the same time", "[variant]")
{
    constexpr Kind KINDS[] = {Kind::Dimming, Kind::Blinds, Kind::Switching};
    constexpr uint8_t PAIRS = CHANNELS / 2;
    static_assert(PAIRS <= std::size(KINDS), "a function for every pair");
    ParameterImage image;
    std::vector<GroupObjectSetup> objects;
    for (uint8_t pair = 0; pair < PAIRS; pair++)
    {
        const uint8_t first = 2 * pair;
        setPair(image, first, first + 1, KINDS[pair]);
        const std::vector<GroupObjectSetup> pairs = pairObjects(first, KINDS[pair]);
        objects.insert(objects.end(), pairs.begin(), pairs.end());
    }
    In2Device device;
    device.download(image, objects);
    device.startUp();

    // all first inputs at once, then all second inputs at once
    for (uint8_t input = 0; input < 2; input++)
    {
        for (uint8_t pair = 0; pair < PAIRS; pair++)
        {
            device.setContact(2 * pair + input, true);
        }
        device.advance(SHORT_KEYPRESS_MS);
        for (uint8_t pair = 0; pair < PAIRS; pair++)
        {
            device.setContact(2 * pair + input, false);
        }
        device.advance(DEFAULT_DEBOUNCE_TIME_MS + SHORT_KEYPRESS_MS);
    }
    for (uint8_t pair = 0; pair < PAIRS; pair++)
    {
        INFO("pair " << static_cast<unsigned>(pair));
        CHECK(device.written(shortObject(2 * pair, KINDS[pair])) == shortValues(KINDS[pair]));
    }
    CHECK(device.sentCount() == 2 * PAIRS);
}

TEST_CASE_METHOD(In2TestFixture, "Variant: The status of every toggling input is requested and answered", "[variant]")
{
    ParameterImage image;
    image.setOctet(ParameterOffset::START_OPTIONS, READ_STATUS_AT_START);
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        image.setToggle(channel, Trigger::Closing);
    }
    In2Device device;
    device.download(image, switchingObjects());
    device.powerUpKeepingSent();
    device.advance((DEFAULT_STARTUP_DELAY_S + 1) * MS_PER_SECOND);

    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        INFO("channel " << static_cast<unsigned>(channel));
        const uint16_t status = objectAddress(channelObject(channel, OBJECT_STATUS));
        CHECK(device.sentCount(status, APCI_GROUP_VALUE_READ_PDU) == 1);
        device.receiveResponse(status, ON);
    }
    device.clearSent();
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        INFO("channel " << static_cast<unsigned>(channel));
        device.moveContact(channel, true);
        CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{OFF});
    }
}

TEST_CASE_METHOD(In2TestFixture, "Variant: A device with all channel objects loads and starts", "[variant]")
{
    In2Device device;
    device.download(switchingImage(), allObjects());
    device.powerUp();
    device.advance(DEFAULT_STARTUP_DELAY_S * MS_PER_SECOND);
    CHECK(inOperation(device) == Values{1});
    device.clearSent();
    device.moveContact(LAST_CHANNEL, true);
    device.moveContact(LAST_CHANNEL, false);
    CHECK(device.written(channelObject(LAST_CHANNEL, OBJECT_SWITCH)) == Values{CHANNEL_SETTINGS[LAST_CHANNEL].value});
}

TEST_CASE_METHOD(In2TestFixture, "Variant: The user EEPROM holds the group addresses up to the limit", "[variant]")
{
    constexpr uint32_t ADDRESSES = maxAddresses();
    static_assert(allocatedOctets(ADDRESSES) <= CAPACITY, "the tables fit");
    static_assert(allocatedOctets(ADDRESSES + 1) > CAPACITY, "one more address does not fit");
    CHECK(ADDRESSES == EXPECTED_MAX_ADDRESSES);

    In2Device device;
    device.download(switchingImage(), objectsWithAddresses(ADDRESSES));
    device.powerUp();
    device.advance(DEFAULT_STARTUP_DELAY_S * MS_PER_SECOND);
    CHECK(inOperation(device) == Values{1});
}

TEST_CASE_METHOD(In2TestFixture, "Variant: A new download and a restart use the parameters of the new download",
                 "[variant]")
{
    In2Device device;
    device.download(switchingImage(), allObjects());
    device.startUp();

    ParameterImage image;
    image.setWord(ParameterOffset::STARTUP_DELAY, 1);
    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        image.setSwitch(channel, Trigger::Opening, channel % 2 == 0);
    }
    device.download(image, allObjects());
    device.powerUp(); // the application reads the tables from the user EEPROM
    device.advance(MS_PER_SECOND);
    CHECK(inOperation(device) == Values{1});
    device.clearSent();

    for (uint8_t channel = 0; channel < CHANNELS; channel++)
    {
        device.moveContact(channel, true);
        device.moveContact(channel, false);
        CHECK(device.written(channelObject(channel, OBJECT_SWITCH)) == Values{channel % 2 == 0});
    }
}
