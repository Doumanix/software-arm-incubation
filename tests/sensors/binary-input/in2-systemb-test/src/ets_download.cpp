/*
 *  ets_download.cpp - Loads an application into a SYSTEM B device the way the ETS does.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include "ets_download.h"

#include "config.h"
#include "counter_journal.h"
#include "host_test.h"

#include <algorithm>
#include <array>
#include <vector>

#include <catch.hpp> // If possible, include catch.hpp as last header

namespace
{
    constexpr uint32_t TYPE_INDEX = 1; // the octet of the descriptor behind the flags
    constexpr unsigned int OCTET_BITS = 8;

    // The tables of the interface objects (KNX 03_05_03 3.9.3.3)
    constexpr uint8_t ADDRESS_TABLE = 1;
    constexpr uint8_t ASSOCIATION_TABLE = 2;
    constexpr uint8_t GROUP_OBJECT_TABLE = 3;
    constexpr uint8_t APPLICATION_PROGRAM = 4;
    constexpr uint8_t SECOND_APPLICATION_PROGRAM = 5;

    // Individual addresses of the download: the device 10.0.0 and the programming tool 10.0.1
    constexpr uint16_t DEVICE_ADDRESS = 0xA000;
    constexpr uint16_t CLIENT_ADDRESS = 0xA001;
    constexpr uint8_t CONTROL_SYSTEM_PRIORITY = 0xB0; // control field of a standard frame, not repeated
    constexpr uint8_t HOP_COUNT_6 = 0x60;             // octet 5 of the frame: hop count 6, address type individual

    // TPCI of the connection oriented services, the sequence number is in bit 5..2 (KNX 03_03_04 Figure 3)
    constexpr uint8_t T_CONNECT = 0x80;
    constexpr uint8_t T_DATA_CONNECTED = 0x40;
    constexpr uint8_t T_ACK = 0xC2;
    constexpr unsigned int BCU_LOOPS_AFTER_ACK = 1;
    constexpr unsigned int SEQUENCE_NUMBER_Pos = 2;
    constexpr unsigned int SEQUENCE_NUMBER_Msk = 0x0F;

    // A_Memory_Write (APCI 1000b + number) and its response in the verify mode, A_PropertyValue_Write and the
    // response (KNX 03_03_07 3.5.1, 3.5.2): the two upper bits of the APCI are in the TPCI octet
    constexpr uint8_t MEMORY_APCI_HIGH = 0x02;
    constexpr uint8_t MEMORY_WRITE = 0x80;
    constexpr uint8_t MEMORY_RESPONSE = 0x40;
    constexpr uint8_t PROPERTY_APCI_HIGH = 0x03;
    constexpr uint8_t PROPERTY_VALUE_READ = 0xD5;
    constexpr uint8_t PROPERTY_VALUE_WRITE = 0xD7;
    constexpr uint8_t PROPERTY_VALUE_RESPONSE = 0xD6;
    constexpr uint8_t PROPERTY_COUNT_ONE = 0x10; // one element in the upper nibble, the start index 1 follows
    constexpr uint8_t PROPERTY_START_ONE = 0x01;
    constexpr size_t MEMORY_CHUNK = 12;            // octets of one A_Memory_Write in a standard frame
    constexpr uint32_t HOST_MEMORY_OFFSET = 0x100; // the Test_Case counts memory addresses from 0100h like the BCU1

    // PROPERTY_LOAD_STATE_CONTROL: load events and states (KNX 03_05_01 4.23.2.3)
    constexpr uint8_t PROPERTY_LOAD_STATE_CONTROL = 0x05;
    constexpr uint8_t PROPERTY_PROGRAM_VERSION = 0x0D;
    constexpr uint8_t EVENT_START_LOADING = 0x01;
    constexpr uint8_t EVENT_LOAD_COMPLETED = 0x02;
    constexpr uint8_t EVENT_ADDITIONAL_LOAD_CONTROL = 0x03;
    constexpr uint8_t EVENT_UNLOAD = 0x04;
    constexpr uint8_t STATE_UNLOADED = 0;
    constexpr uint8_t STATE_LOADED = 1;
    constexpr uint8_t STATE_LOADING = 2;
    constexpr size_t LOAD_CONTROL_SIZE = 10; // PDT_CONTROL: the event, then the parameters of the event
    constexpr uint8_t SEGMENT_DATA_RELATIVE_ALLOCATION = 0x0B; // 03_05_03 3.5.1.2
    constexpr size_t LOAD_EVENT_INDEX = 0;                     // the first octet of the load control
    constexpr size_t MEMORY_APCI_INDEX = 0;     // the first octet of the memory APDU: the APCI and the number
    constexpr size_t ALLOCATION_SIZE_INDEX = 4; // the size of the segment, 2 octets, in the load control octets 4 and 5
    constexpr size_t ALLOCATION_TYPE_INDEX = 1;

    /// The octets of an APDU from the TPCI octet on, the length field of the frame counts the octets behind the first
    using Apdu = std::vector<uint8_t>;

    /// Builds the telegrams of the download with their sequence numbers
    class DownloadBuilder
    {
    public:
        void connect() { frameFromClient({T_CONNECT}); }

        /// A connected request, the T_ACK of the device, the response and the T_ACK of the client
        void exchange(const uint8_t apciHigh, const Apdu& request, const Apdu& response)
        {
            frameFromClient(withTpci(apciHigh, request));
            frameFromDevice({tpciAck()}, BCU_LOOPS_AFTER_ACK);
            frameFromDevice(withTpci(apciHigh, response));
            frameFromClient({tpciAck()});
            sequence = (sequence + 1) & SEQUENCE_NUMBER_Msk;
        }

        void loadEvent(const uint8_t object, const uint8_t event, const uint8_t state)
        {
            Apdu control(LOAD_CONTROL_SIZE, 0);
            control[LOAD_EVENT_INDEX] = event;
            propertyWrite(object, PROPERTY_LOAD_STATE_CONTROL, control, {state});
        }

        void allocate(const uint8_t object, const uint16_t size)
        {
            Apdu control(LOAD_CONTROL_SIZE, 0);
            control[LOAD_EVENT_INDEX] = EVENT_ADDITIONAL_LOAD_CONTROL;
            control[ALLOCATION_TYPE_INDEX] = SEGMENT_DATA_RELATIVE_ALLOCATION;
            control[ALLOCATION_SIZE_INDEX] = static_cast<uint8_t>(size >> OCTET_BITS);
            control[ALLOCATION_SIZE_INDEX + 1] = static_cast<uint8_t>(size);
            propertyWrite(object, PROPERTY_LOAD_STATE_CONTROL, control, {STATE_LOADING});
        }

        void propertyWrite(const uint8_t object, const uint8_t property, const Apdu& data, const Apdu& readBack)
        {
            Apdu request = {PROPERTY_VALUE_WRITE, object, property, PROPERTY_COUNT_ONE, PROPERTY_START_ONE};
            request.insert(request.end(), data.begin(), data.end());
            Apdu response = {PROPERTY_VALUE_RESPONSE, object, property, PROPERTY_COUNT_ONE, PROPERTY_START_ONE};
            response.insert(response.end(), readBack.begin(), readBack.end());
            exchange(PROPERTY_APCI_HIGH, request, response);
        }

        /// A_PropertyValue_Read of one element, the device answers with @p value
        void propertyRead(const uint8_t object, const uint8_t property, const Apdu& value)
        {
            const Apdu request = {PROPERTY_VALUE_READ, object, property, PROPERTY_COUNT_ONE, PROPERTY_START_ONE};
            Apdu response = {PROPERTY_VALUE_RESPONSE, object, property, PROPERTY_COUNT_ONE, PROPERTY_START_ONE};
            response.insert(response.end(), value.begin(), value.end());
            exchange(PROPERTY_APCI_HIGH, request, response);
        }

        /// Writes @p data in pieces to the memory; @p address is the address in the memory of the device
        void writeMemory(const uint32_t address, const std::vector<uint8_t>& data)
        {
            for (size_t first = 0; first < data.size(); first += MEMORY_CHUNK)
            {
                const size_t count = std::min(MEMORY_CHUNK, data.size() - first);
                const uint32_t chunkAddress = address + static_cast<uint32_t>(first);
                Apdu request = {static_cast<uint8_t>(MEMORY_WRITE | count),
                                static_cast<uint8_t>(chunkAddress >> OCTET_BITS), static_cast<uint8_t>(chunkAddress)};
                request.insert(request.end(), data.begin() + first, data.begin() + first + count);
                Apdu response = request;
                response[MEMORY_APCI_INDEX] = static_cast<uint8_t>(MEMORY_RESPONSE | count);
                exchange(MEMORY_APCI_HIGH, request, response);
            }
        }

        /// The steps of the Test_Case, ended by the END step
        std::vector<Telegram> steps()
        {
            std::vector<Telegram> result = telegrams;
            result.push_back(makeStep(END, {}));
            return result;
        }

    private:
        [[nodiscard]] uint8_t tpciAck() const
        {
            return static_cast<uint8_t>(T_ACK | (sequence << SEQUENCE_NUMBER_Pos));
        }

        /// The first octet of a connected APDU: T_Data_Connected, the sequence number and the upper bits of the APCI
        [[nodiscard]] Apdu withTpci(const uint8_t apciHigh, Apdu apdu) const
        {
            const uint8_t tpci = static_cast<uint8_t>(T_DATA_CONNECTED | (sequence << SEQUENCE_NUMBER_Pos) | apciHigh);
            apdu.insert(apdu.begin(), tpci);
            return apdu;
        }

        static Telegram makeStep(const TelegramType type, const std::vector<uint8_t>& frame,
                                 const unsigned int loops = 0)
        {
            REQUIRE(frame.size() <= TelegramBufferSize);
            Telegram step = {type, static_cast<int>(frame.size()), loops, 0, nullptr, {}};
            std::copy(frame.begin(), frame.end(), step.bytes);
            return step;
        }

        static std::vector<uint8_t> frame(const uint16_t source, const uint16_t destination, const Apdu& apdu)
        {
            std::vector<uint8_t> result = {
                    CONTROL_SYSTEM_PRIORITY,           static_cast<uint8_t>(source >> OCTET_BITS),
                    static_cast<uint8_t>(source),      static_cast<uint8_t>(destination >> OCTET_BITS),
                    static_cast<uint8_t>(destination), static_cast<uint8_t>(HOP_COUNT_6 | (apdu.size() - 1))};
            result.insert(result.end(), apdu.begin(), apdu.end());
            return result;
        }

        void frameFromClient(const Apdu& apdu)
        {
            telegrams.push_back(makeStep(TEL_RX, frame(CLIENT_ADDRESS, DEVICE_ADDRESS, apdu)));
        }

        /// A frame the device sends, @p loops runs of the BCU loop follow, which prepare the next frame of the device
        void frameFromDevice(const Apdu& apdu, const unsigned int loops = 0)
        {
            telegrams.push_back(makeStep(TEL_TX, frame(DEVICE_ADDRESS, CLIENT_ADDRESS, apdu), loops));
        }

        std::vector<Telegram> telegrams;
        unsigned int sequence = 0;
    };

    /// What the journal of the counts held before the download. The Test_Case starts with a blank flash, a device keeps
    /// its flash over a download.
    std::vector<uint8_t> journalBeforeDownload;

    void restoreJournal()
    {
        const CounterJournalRegion region = counterJournalRegion();
        std::copy(journalBeforeDownload.begin(), journalBeforeDownload.end(), region.start);
    }

    /// Setup of the Test_Case: the own address and the verify mode, in which a memory write is answered with its data
    void downloadSetup(Telegram* steps, const uint16_t stepCount)
    {
        // setup() of the application has called begin() of the BCU again, which stops the bus
        startBusAfterSetup(bcuUnderTest);
        bcuUnderTest->setOwnAddress(DEVICE_ADDRESS);
        bcuUnderTest->userRam->deviceControl() |= DEVCTRL_MEM_AUTO_RESPONSE;
        telegramPreparation(bcuUnderTest, steps, stepCount);
    }

    /// Runs the steps of @p builder as the Test_Case of the application
    void runLikeEts(SYSTEMB& device, const char* name, DownloadBuilder& builder)
    {
        std::vector<Telegram> steps = builder.steps();
        const CounterJournalRegion region = counterJournalRegion();
        journalBeforeDownload.assign(region.start, region.start + region.sectorCount * FLASH_SECTOR_SIZE);
        Test_Case test_case = {name,    MANUFACTURER_ID, APPLICATION_NUMBER, APPLICATION_VERSION,
                               0,       restoreJournal,  downloadSetup,      nullptr,
                               nullptr, nullptr,         steps.data()};
        executeTestOnBcu(&device, &test_case);
    }

    std::vector<uint8_t> tableWithLength(const uint16_t entries, const std::vector<uint8_t>& content)
    {
        std::vector<uint8_t> table = {static_cast<uint8_t>(entries >> OCTET_BITS), static_cast<uint8_t>(entries)};
        table.insert(table.end(), content.begin(), content.end());
        return table;
    }
} // namespace

EtsApplication makeEtsApplication(const ParameterImage& image, const std::vector<GroupObjectSetup>& objects)
{
    EtsApplication application;
    application.parameters = image.octets();

    std::vector<uint16_t> groupAddresses;
    for (const GroupObjectSetup& object: objects)
    {
        if (std::find(groupAddresses.begin(), groupAddresses.end(), object.groupAddress) == groupAddresses.end())
        {
            groupAddresses.push_back(object.groupAddress);
        }
    }

    std::vector<uint8_t> addresses;
    for (const uint16_t address: groupAddresses)
    {
        addresses.push_back(static_cast<uint8_t>(address >> OCTET_BITS));
        addresses.push_back(static_cast<uint8_t>(address));
    }
    application.addressTable = tableWithLength(static_cast<uint16_t>(groupAddresses.size()), addresses);

    // Entry of the association table: the number of the group address in the address table and the number of the
    // group object, both from 1 (KNX 03_05_01 4.17.5.2.5)
    std::vector<uint8_t> associations;
    for (const GroupObjectSetup& object: objects)
    {
        const auto position = std::find(groupAddresses.begin(), groupAddresses.end(), object.groupAddress);
        const uint16_t addressNumber = static_cast<uint16_t>(position - groupAddresses.begin() + 1);
        const uint16_t objectNumber = static_cast<uint16_t>(object.number + 1);
        associations.push_back(static_cast<uint8_t>(addressNumber >> OCTET_BITS));
        associations.push_back(static_cast<uint8_t>(addressNumber));
        associations.push_back(static_cast<uint8_t>(objectNumber >> OCTET_BITS));
        associations.push_back(static_cast<uint8_t>(objectNumber));
    }
    application.associationTable = tableWithLength(static_cast<uint16_t>(objects.size()), associations);

    // Descriptor of a group object: the flags, then the type
    std::vector<uint8_t> descriptors(GROUP_OBJECT_COUNT * DESCRIPTOR_SIZE, 0);
    for (const GroupObjectSetup& object: objects)
    {
        descriptors.at(object.number * DESCRIPTOR_SIZE) = object.flags;
        descriptors.at(object.number * DESCRIPTOR_SIZE + TYPE_INDEX) = object.type;
    }
    application.groupObjectTable = tableWithLength(GROUP_OBJECT_COUNT, descriptors);
    return application;
}

void downloadLikeEts(SYSTEMB& device, const EtsApplication& application)
{
    // The segments are allocated one behind the other from the start of the allocation range
    const std::array<const std::vector<uint8_t>*, 4> segments = {&application.groupObjectTable, &application.parameters,
                                                                 &application.addressTable,
                                                                 &application.associationTable};
    const std::array<uint8_t, 4> objects = {GROUP_OBJECT_TABLE, APPLICATION_PROGRAM, ADDRESS_TABLE, ASSOCIATION_TABLE};

    DownloadBuilder download;
    download.connect();
    for (uint8_t object = SECOND_APPLICATION_PROGRAM; object >= ADDRESS_TABLE; object--)
    {
        download.loadEvent(object, EVENT_UNLOAD, STATE_UNLOADED);
    }
    download.loadEvent(APPLICATION_PROGRAM, EVENT_START_LOADING, STATE_LOADING);

    uint32_t address = UserEepromSYSTEMB::ALLOCATION_START;
    for (size_t i = 0; i < segments.size(); i++)
    {
        const uint16_t size = static_cast<uint16_t>(segments[i]->size());
        if (objects[i] != APPLICATION_PROGRAM)
        {
            download.loadEvent(objects[i], EVENT_START_LOADING, STATE_LOADING);
        }
        download.allocate(objects[i], size);
        // The Test_Case moves a memory address by the start of the user EEPROM, as it does for the other masks
        download.writeMemory(address - UserEepromSYSTEMB::USER_EEPROM_START + HOST_MEMORY_OFFSET, *segments[i]);
        address += size;
    }

    download.propertyWrite(APPLICATION_PROGRAM, PROPERTY_PROGRAM_VERSION,
                           {static_cast<uint8_t>(MANUFACTURER_ID >> OCTET_BITS), static_cast<uint8_t>(MANUFACTURER_ID),
                            static_cast<uint8_t>(APPLICATION_NUMBER >> OCTET_BITS),
                            static_cast<uint8_t>(APPLICATION_NUMBER), APPLICATION_VERSION},
                           {static_cast<uint8_t>(MANUFACTURER_ID >> OCTET_BITS), static_cast<uint8_t>(MANUFACTURER_ID),
                            static_cast<uint8_t>(APPLICATION_NUMBER >> OCTET_BITS),
                            static_cast<uint8_t>(APPLICATION_NUMBER), APPLICATION_VERSION});
    for (uint8_t object = APPLICATION_PROGRAM; object >= ADDRESS_TABLE; object--)
    {
        download.loadEvent(object, EVENT_LOAD_COMPLETED, STATE_LOADED);
    }

    runLikeEts(device, "Download like the ETS", download);
}

void readPropertyLikeEts(SYSTEMB& device, const uint8_t objectIdx, const uint8_t propertyId,
                         const std::vector<uint8_t>& value)
{
    DownloadBuilder read;
    read.connect();
    read.propertyRead(objectIdx, propertyId, value);
    runLikeEts(device, "Read a property like the ETS", read);
}
