/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <array>
#include <cstring>

#include <sblib/eibMASK0701.h>
#include <sblib/eib/datapoint_types.h>
#include <iap_emu.h>

#include <BME688Item.h>
#include <HelperFunctions.h>

#include <catch.hpp>

namespace
{
    constexpr uint8_t SensorAddress = 0x77;
    constexpr uint8_t FirstObject = 1;
    constexpr uint16_t ObjectRam = 0x5FC;  //!< as app_main.cpp
    constexpr uint16_t FlagsTable = 0x6C5; //!< as app_main.cpp
    constexpr uint16_t ComTable = 0x4400;  //!< somewhere in the user EEPROM
    constexpr uint32_t MeasurementStart = 1000;

    constexpr uint8_t RegField0 = 0x1D;
    constexpr uint8_t RegGasHigh = 0x2C; //!< gas_r_msb of field 0, the variant "gas high" (BME688)
    constexpr uint8_t RegCtrlMeas = 0x74;
    constexpr uint8_t RegChipId = 0xD0;
    constexpr uint8_t RegSoftReset = 0xE0;
    constexpr uint8_t RegVariantId = 0xF0;
    constexpr uint8_t ModeMask = 0x03;
    constexpr uint8_t ForcedMode = 0x01;
    constexpr uint8_t NewData = 0x80;
    constexpr uint8_t GasValidStable = 0x30; //!< gas_valid_r and heat_stab_r in gas_r_lsb

    /**
     * Register level stand-in of a BME688 at the I2C bus: the Bosch API reads and writes its registers through the
     * callbacks below. A write of the forced mode completes the measurement at once: new data, back to sleep.
     */
    struct FakeSensor
    {
        std::array<uint8_t, 256> registers{};
        bool present = true;   //!< false: every transfer fails, as with a sensor that doesn't acknowledge
        bool newData = true;   //!< a measurement sets the new data bit of field 0
        bool gasValid = true;  //!< a measurement sets gas valid and heater stable
        int transfers = 0;     //!< I2C transfers, also failed ones
        int resets = 0;        //!< soft resets
        int measurements = 0;  //!< forced measurements started
        uint32_t waitedUs = 0; //!< sum of the waits of the Bosch API

        FakeSensor()
        {
            registers[RegChipId] = 0x61;
            registers[RegVariantId] = 0x01; // BME688
            // calibration data 0x8A-0xA0, 0xE1-0xEE, 0x00-0x04: any values, the tests compare with the Bosch API
            for (int i = 0; i < 23; i++)
            {
                registers[0x8A + i] = static_cast<uint8_t>(0x31 + 7 * i);
            }
            for (int i = 0; i < 14; i++)
            {
                registers[0xE1 + i] = static_cast<uint8_t>(0x52 + 5 * i);
            }
            for (int i = 0; i < 5; i++)
            {
                registers[0x00 + i] = static_cast<uint8_t>(0x10 + 3 * i);
            }
            // raw values of field 0: pressure, temperature, humidity, gas (high byte, low bits and range)
            const uint8_t raw[] = {0x5A, 0x3C, 0x80, 0x7F, 0x21, 0x40, 0x5C, 0x93};
            std::memcpy(&registers[RegField0 + 2], raw, sizeof(raw));
            registers[RegGasHigh] = 0x9B;
            registers[RegGasHigh + 1] = 0x45;
        }

        void write(const uint8_t reg, const uint8_t value)
        {
            registers[reg] = value;
            if ((reg == RegSoftReset) && (value == 0xB6))
            {
                resets++;
            }
            if ((reg == RegCtrlMeas) && ((value & ModeMask) == ForcedMode))
            {
                measurements++;
                registers[RegCtrlMeas] = value & ~ModeMask; // done, back in sleep mode
                registers[RegField0] = 0;
                if (newData)
                {
                    registers[RegField0] = NewData;
                }
                registers[RegGasHigh + 1] &= ~GasValidStable;
                if (gasValid)
                {
                    registers[RegGasHigh + 1] |= GasValidStable;
                }
            }
        }
    };

    FakeSensor* sensor = nullptr;

    bool acknowledged(void* intf)
    {
        sensor->transfers++;
        return sensor->present && (*static_cast<const uint8_t*>(intf) == SensorAddress);
    }

    BME68X_INTF_RET_TYPE fakeRead(const uint8_t reg, uint8_t* data, const uint32_t length, void* intf)
    {
        if (!acknowledged(intf))
        {
            return BME68X_E_COM_FAIL;
        }
        for (uint32_t i = 0; i < length; i++)
        {
            data[i] = sensor->registers[(reg + i) & 0xFF];
        }
        return BME68X_INTF_RET_SUCCESS;
    }

    BME68X_INTF_RET_TYPE fakeWrite(const uint8_t reg, const uint8_t* data, const uint32_t length, void* intf)
    {
        if (!acknowledged(intf))
        {
            return BME68X_E_COM_FAIL;
        }
        sensor->write(reg, data[0]);
        for (uint32_t i = 1; i + 1 < length; i += 2)
        {
            sensor->write(data[i], data[i + 1]);
        }
        return BME68X_INTF_RET_SUCCESS;
    }

    void fakeWait(const uint32_t period, void*)
    {
        sensor->waitedUs += period;
    }

    /** The item with the fake sensor instead of the I2C master. */
    class TestItem : public BME688Item
    {
    public:
        TestItem(BME688Config* config, uint16_t& objRamPointer) :
            BME688Item(FirstObject, config, nullptr, objRamPointer)
        {
            dev.read = fakeRead;
            dev.write = fakeWrite;
            dev.delay_us = fakeWait;
        }

        using BME688Item::measureMs;
        using BME688Item::nextAction;
        using BME688Item::publish;
    };

    /**
     * Segment 0x6000 as ETS writes it, read back from a device: SHT4x (prefan 20 s, premeasure 5 s, delay 60 s,
     * offset 0), then the BME688 with its default values (delay 60 s, offset 0, heater 300 °C for 100 ms, 0x77).
     */
    constexpr uint8_t EtsSegment[] = {0x14, 0x00, 0x05, 0x00, 0x3C, 0x00, 0x00, 0x00,
                                      0x3C, 0x00, 0x00, 0x00, 0x2C, 0x01, 0x64, 0x00, 0x77};
    constexpr int BME688Start = 8; //!< the BME688 follows the SHT4x in EtsSegment

    /** @return the configuration from EtsSegment */
    BME688Config etsConfig()
    {
        BME688Config c;
        std::memcpy(&c, &EtsSegment[BME688Start], sizeof(c));
        return c;
    }

    /** @return the configuration from EtsSegment with the delay and the offset written low byte first, as ETS */
    BME688Config config(const uint16_t delaySeconds, const int offsetHundredths = 0)
    {
        BME688Config c = etsConfig();
        const uint16_t offset = floatToDpt9(offsetHundredths);
        uint8_t* bytes = reinterpret_cast<uint8_t*>(&c);
        bytes[0] = static_cast<uint8_t>(delaySeconds);
        bytes[1] = static_cast<uint8_t>(delaySeconds >> 8);
        bytes[2] = static_cast<uint8_t>(offset);
        bytes[3] = static_cast<uint8_t>(offset >> 8);
        return c;
    }

    /** A MASK0701 with a com object table, the layout of the MultiSensorAktor and the fake sensor. */
    class Fixture
    {
    public:
        Fixture()
        {
            IAP_Init_Flash(0xff);
            bcu.begin(0x13A, 0x01, 0x0B);
            const uint8_t table[] = {FirstObject + BME688Item::ObjectCount, FlagsTable >> 8, FlagsTable & 0xFF};
            REQUIRE(bcu.userEeprom->setCommsTabAddr(ComTable));
            REQUIRE(bcu.userEeprom->write(ComTable, table, sizeof(table)));
            com = bcu.comObjects;
            GenericItem::comObjects = com;
            com->setObjectLayout(&HelperFunctions::layout);
            HelperFunctions::setFlagsTablePtr(com, FlagsTable);
            sensor = &fake;
        }

        ~Fixture()
        {
            com->setObjectLayout(nullptr);
            GenericItem::comObjects = nullptr;
            sensor = nullptr;
        }

        Fixture(const Fixture&) = delete;
        Fixture& operator=(const Fixture&) = delete;

        /** @return value of a DPT 9 object, as the bus gets it after the byte reversal of the sblib */
        [[nodiscard]] uint16_t dpt9(const int object) const
        {
            const uint8_t* value = com->objectValuePtr(FirstObject + object);
            return static_cast<uint16_t>(value[0] | (value[1] << 8));
        }

        [[nodiscard]] float dpt14(const int object) const
        {
            float value;
            std::memcpy(&value, com->objectValuePtr(FirstObject + object), sizeof(value));
            return value;
        }

        [[nodiscard]] uint8_t bit(const int object) const { return *com->objectValuePtr(FirstObject + object); }

        /** @return true if the object wants to be sent; clears the request */
        bool sent(const int object)
        {
            const int objno = FirstObject + object;
            uint8_t* flags = com->objectFlagsTable() + (objno >> 1);
            const int shift = (objno & 1) * 4;
            const bool request = ((*flags >> shift) & COMFLAG_TRANSREQ) == COMFLAG_TRANSREQ;
            *flags &= static_cast<uint8_t>(~(0x0F << shift));
            return request;
        }

        void clearRequests()
        {
            for (int i = 0; i < BME688Item::ObjectCount; i++)
            {
                (void)sent(i);
            }
        }

        MASK0701 bcu;
        ComObjects* com = nullptr;
        FakeSensor fake;
        uint16_t objRamPointer = ObjectRam;
    };

    /** The values of field 0 as the Bosch API calculates them, on a device of its own. */
    bme68x_data reference()
    {
        static uint8_t address = SensorAddress;
        bme68x_dev dev{};
        dev.intf = BME68X_I2C_INTF;
        dev.intf_ptr = &address;
        dev.read = fakeRead;
        dev.write = fakeWrite;
        dev.delay_us = fakeWait;
        dev.amb_temp = 25;
        REQUIRE(bme68x_init(&dev) == BME68X_OK);
        REQUIRE(bme68x_set_op_mode(BME68X_FORCED_MODE, &dev) == BME68X_OK);
        bme68x_data data{};
        uint8_t count = 0;
        REQUIRE(bme68x_get_data(BME68X_FORCED_MODE, &data, &count, &dev) == BME68X_OK);
        REQUIRE(count == 1);
        return data;
    }

    /** @return registers res_heat_0 and gas_wait_0 as the Bosch API sets them for the heater, on a device of its own */
    std::array<uint8_t, 2> heaterRegisters(const uint16_t temperature, const uint16_t duration)
    {
        static uint8_t address = SensorAddress;
        bme68x_dev dev{};
        dev.intf = BME68X_I2C_INTF;
        dev.intf_ptr = &address;
        dev.read = fakeRead;
        dev.write = fakeWrite;
        dev.delay_us = fakeWait;
        dev.amb_temp = 25;
        REQUIRE(bme68x_init(&dev) == BME68X_OK);
        bme68x_heatr_conf heater{};
        heater.enable = BME68X_ENABLE;
        heater.heatr_temp = temperature;
        heater.heatr_dur = duration;
        REQUIRE(bme68x_set_heatr_conf(BME68X_FORCED_MODE, &heater, &dev) == BME68X_OK);
        return {sensor->registers[BME68X_REG_RES_HEAT0], sensor->registers[BME68X_REG_GAS_WAIT0]};
    }
} // namespace

TEST_CASE("BME688 configuration as ETS writes it, low byte first", "[BME688Item]")
{
    REQUIRE(sizeof(BME688Config) == 9);
    Fixture f;
    BME688Config c = etsConfig();
    TestItem item(&c, f.objRamPointer);

    item.Loop(MeasurementStart, -1); // init and configuration
    const uint8_t resHeat = f.fake.registers[BME68X_REG_RES_HEAT0];
    const uint8_t gasWait = f.fake.registers[BME68X_REG_GAS_WAIT0];
    REQUIRE(gasWait == 0x59); // 100 ms: 25 * 4
    f.fake = FakeSensor();
    const std::array<uint8_t, 2> expected = heaterRegisters(300, 100);
    REQUIRE(resHeat == expected[0]);
    REQUIRE(gasWait == expected[1]);
    REQUIRE(item.measureMs > 100);
    REQUIRE(item.measureMs < 200);

    item.Loop(MeasurementStart, -1); // start
    const uint32_t read = MeasurementStart + item.measureMs;
    item.Loop(read, -1);
    f.clearRequests();
    item.Loop(read + 60000 - 1, -1);
    REQUIRE(f.fake.measurements == 1);
    item.Loop(read + 60000, -1); // the next measurement after 60 s
    REQUIRE(f.fake.measurements == 2);

    bme68x_data data{};
    data.temperature = 21.37f;
    data.status = NewData;
    item.publish(data);
    REQUIRE(f.dpt9(BME688Item::TemperatureObject) == floatToDpt9(2137)); // offset 0
}

TEST_CASE("BME688 values in 1/100 are rounded", "[BME688Item]")
{
    REQUIRE(BME688Item::hundredths(21.376f) == 2138);
    REQUIRE(BME688Item::hundredths(21.374f) == 2137);
    REQUIRE(BME688Item::hundredths(0.004f) == 0);
    REQUIRE(BME688Item::hundredths(-0.004f) == 0);
    REQUIRE(BME688Item::hundredths(-1.006f) == -101);
    REQUIRE(BME688Item::hundredths(98765.4f) == 9876540); // a float resolves 1/128 Pa there
}

TEST_CASE("BME688 values in the DPTs", "[BME688Item]")
{
    Fixture f;
    BME688Config c = config(60, -150);
    TestItem item(&c, f.objRamPointer);
    REQUIRE(f.objRamPointer == ObjectRam + 2 + 2 + 2 + 4 + 1);

    bme68x_data data{};
    data.temperature = 21.37f;
    data.humidity = 45.5f;
    data.pressure = 98765.4f;
    data.gas_resistance = 12345.6f;
    data.status = NewData | GasValidStable;
    f.clearRequests();
    item.publish(data);

    SECTION("temperature with the offset, humidity and pressure as DPT 9")
    {
        REQUIRE(f.dpt9(BME688Item::TemperatureObject) == floatToDpt9(2137 - 150));
        REQUIRE(f.dpt9(BME688Item::HumidityObject) == floatToDpt9(4550));
        REQUIRE(f.dpt9(BME688Item::PressureObject) == floatToDpt9(9876540));
        REQUIRE(f.sent(BME688Item::TemperatureObject));
        REQUIRE(f.sent(BME688Item::HumidityObject));
        REQUIRE(f.sent(BME688Item::PressureObject));
    }

    SECTION("gas resistance as DPT 14 in Ohm")
    {
        REQUIRE(f.dpt14(BME688Item::GasObject) == 12345.6f);
        REQUIRE(f.sent(BME688Item::GasObject));
        REQUIRE_FALSE(f.sent(BME688Item::ErrorObject));
    }

    SECTION("no gas resistance without a valid gas measurement on a stable heater")
    {
        for (const uint8_t status: {NewData, static_cast<uint8_t>(NewData | BME68X_GASM_VALID_MSK),
                                    static_cast<uint8_t>(NewData | BME68X_HEAT_STAB_MSK)})
        {
            f.clearRequests();
            data.status = status;
            data.gas_resistance = 1.0f;
            item.publish(data);
            REQUIRE(f.dpt14(BME688Item::GasObject) == 12345.6f);
            REQUIRE_FALSE(f.sent(BME688Item::GasObject));
            REQUIRE(f.sent(BME688Item::TemperatureObject));
        }
    }
}

TEST_CASE("BME688 state machine measures without waiting in Loop", "[BME688Item]")
{
    Fixture f;
    BME688Config c = config(60);
    TestItem item(&c, f.objRamPointer);
    const bme68x_data expected = reference();
    f.fake = FakeSensor();

    item.Loop(MeasurementStart, -1); // init and configuration
    REQUIRE(f.fake.resets == 1);
    REQUIRE(f.fake.waitedUs == 10000); // only the soft reset in bme68x_init()
    REQUIRE(f.fake.measurements == 0);
    REQUIRE(item.measureMs > 100);
    REQUIRE(item.measureMs < 200);

    item.Loop(MeasurementStart, -1); // start
    REQUIRE(f.fake.measurements == 1);
    f.clearRequests();
    const int transfers = f.fake.transfers;

    item.Loop(MeasurementStart + item.measureMs - 1, -1); // measurement still running
    REQUIRE(f.fake.transfers == transfers);
    REQUIRE_FALSE(f.sent(BME688Item::TemperatureObject));

    item.Loop(MeasurementStart + item.measureMs, -1); // read
    REQUIRE(f.fake.waitedUs == 10000);
    REQUIRE(f.dpt9(BME688Item::TemperatureObject) == floatToDpt9(BME688Item::hundredths(expected.temperature)));
    REQUIRE(f.dpt9(BME688Item::HumidityObject) == floatToDpt9(BME688Item::hundredths(expected.humidity)));
    REQUIRE(f.dpt9(BME688Item::PressureObject) == floatToDpt9(BME688Item::hundredths(expected.pressure)));
    REQUIRE(f.dpt14(BME688Item::GasObject) == expected.gas_resistance);
    REQUIRE(f.bit(BME688Item::ErrorObject) == 0);
    for (int i = 0; i < BME688Item::ObjectCount; i++)
    {
        REQUIRE(f.sent(i));
    }

    SECTION("the next measurement starts after the delay, without a new initialization")
    {
        const uint32_t read = MeasurementStart + item.measureMs;
        item.Loop(read + 60000 - 1, -1);
        REQUIRE(f.fake.measurements == 1);
        item.Loop(read + 60000, -1);
        REQUIRE(f.fake.measurements == 2);
        REQUIRE(f.fake.resets == 1);
        item.Loop(read + 60000 + item.measureMs, -1);
        REQUIRE(f.sent(BME688Item::TemperatureObject));
        REQUIRE_FALSE(f.sent(BME688Item::ErrorObject)); // unchanged
    }

    SECTION("no new data: error, then a new initialization after the delay")
    {
        const uint32_t read = MeasurementStart + item.measureMs;
        f.fake.newData = false;
        item.Loop(read + 60000, -1);
        const uint32_t waited = f.fake.waitedUs;
        item.Loop(read + 60000 + item.measureMs, -1);
        REQUIRE(f.fake.waitedUs - waited == 50000); // bme68x_get_data(): 5 polls of BME68X_PERIOD_POLL
        REQUIRE(f.bit(BME688Item::ErrorObject) == 1);
        REQUIRE(f.sent(BME688Item::ErrorObject));
        REQUIRE_FALSE(f.sent(BME688Item::TemperatureObject));

        f.fake.newData = true;
        const uint32_t failed = read + 60000 + item.measureMs;
        item.Loop(failed + 60000 - 1, -1);
        REQUIRE(f.fake.resets == 1);
        item.Loop(failed + 60000, -1);
        REQUIRE(f.fake.resets == 2);
    }
}

TEST_CASE("BME688 timing across the overflow of millis()", "[BME688Item]")
{
    Fixture f;
    BME688Config c = config(1);
    TestItem item(&c, f.objRamPointer);
    const uint32_t start = 0xFFFFFFFF - 100;
    item.nextAction = start; // as if the device had been running for 49 days

    item.Loop(start, -1);
    item.Loop(start, -1);
    REQUIRE(f.fake.measurements == 1);
    item.Loop(start + item.measureMs, -1); // after the overflow
    REQUIRE(f.sent(BME688Item::TemperatureObject));
    const uint32_t read = start + item.measureMs;
    item.Loop(read + 999, -1);
    REQUIRE(f.fake.measurements == 1);
    item.Loop(read + 1000, -1);
    REQUIRE(f.fake.measurements == 2);
}

TEST_CASE("BME688 missing sensor", "[BME688Item]")
{
    Fixture f;
    f.fake.present = false;

    SECTION("error object once, retry after the delay")
    {
        BME688Config c = config(30);
        TestItem item(&c, f.objRamPointer);
        f.clearRequests();
        item.Loop(MeasurementStart, -1);
        REQUIRE(f.bit(BME688Item::ErrorObject) == 1);
        REQUIRE(f.sent(BME688Item::ErrorObject));
        REQUIRE_FALSE(f.sent(BME688Item::TemperatureObject));

        const int transfers = f.fake.transfers;
        item.Loop(MeasurementStart + 30000 - 1, -1);
        REQUIRE(f.fake.transfers == transfers);
        item.Loop(MeasurementStart + 30000, -1);
        REQUIRE(f.fake.transfers > transfers);
        REQUIRE_FALSE(f.sent(BME688Item::ErrorObject)); // still failing, not sent again

        f.fake.present = true;
        item.Loop(MeasurementStart + 60000, -1);
        item.Loop(MeasurementStart + 60000, -1);
        item.Loop(MeasurementStart + 60000 + item.measureMs, -1);
        REQUIRE(f.bit(BME688Item::ErrorObject) == 0);
        REQUIRE(f.sent(BME688Item::ErrorObject));
        REQUIRE(f.sent(BME688Item::TemperatureObject));
    }

    SECTION("a delay of 0 retries after RetryMs")
    {
        BME688Config c = config(0);
        TestItem item(&c, f.objRamPointer);
        item.Loop(MeasurementStart, -1);
        const int transfers = f.fake.transfers;
        item.Loop(MeasurementStart + BME688Item::RetryMs - 1, -1);
        REQUIRE(f.fake.transfers == transfers);
        item.Loop(MeasurementStart + BME688Item::RetryMs, -1);
        REQUIRE(f.fake.transfers > transfers);
    }

    SECTION("another I2C address")
    {
        f.fake.present = true;
        BME688Config c = config(30);
        c.Address = 0x76;
        TestItem item(&c, f.objRamPointer);
        item.Loop(MeasurementStart, -1);
        REQUIRE(f.bit(BME688Item::ErrorObject) == 1);
        REQUIRE(f.fake.measurements == 0);
    }
}

TEST_CASE("BME688 wrong chip id", "[BME688Item]")
{
    Fixture f;
    f.fake.registers[RegChipId] = 0x60;
    BME688Config c = config(30);
    TestItem item(&c, f.objRamPointer);
    item.Loop(MeasurementStart, -1);
    REQUIRE(f.bit(BME688Item::ErrorObject) == 1);
    REQUIRE(f.sent(BME688Item::ErrorObject));
    item.Loop(MeasurementStart, -1);
    REQUIRE(f.fake.measurements == 0);
    REQUIRE(f.fake.resets == 1);
}
