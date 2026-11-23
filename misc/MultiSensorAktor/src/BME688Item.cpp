/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#include <BME688Item.h>

#include <sblib/eib/datapoint_types.h>
#include <sblib/i2c_master.h>
#include <sblib/timer.h>
#include <cstring>

#include <HelperFunctions.h>

namespace
{
    constexpr int8_t AmbientTemperature = 25; //!< °C, for the heater resistance of the Bosch API

    /** I2C read of the Bosch API: register address, repeated START, data. */
    BME68X_INTF_RET_TYPE readRegisters(const uint8_t reg, uint8_t* data, const uint32_t length, void* intf)
    {
        const uint8_t address = *static_cast<const uint8_t*>(intf);
        if (i2cMaster.writeReadWithRetry(address, &reg, 1, data, length) != I2cMasterResult::Ok)
        {
            return BME68X_E_COM_FAIL;
        }
        return BME68X_INTF_RET_SUCCESS;
    }

    /** I2C write of the Bosch API: the first register address, then the data (pairs of address and value). */
    BME68X_INTF_RET_TYPE writeRegisters(const uint8_t reg, const uint8_t* data, const uint32_t length, void* intf)
    {
        uint8_t buffer[BME68X_LEN_INTERLEAVE_BUFF];
        if (length >= sizeof(buffer))
        {
            return BME68X_E_INVALID_LENGTH;
        }
        buffer[0] = reg;
        memcpy(&buffer[1], data, length);
        const uint8_t address = *static_cast<const uint8_t*>(intf);
        if (i2cMaster.writeWithRetry(address, buffer, length + 1) != I2cMasterResult::Ok)
        {
            return BME68X_E_COM_FAIL;
        }
        return BME68X_INTF_RET_SUCCESS;
    }

    /** Wait of the Bosch API, only in bme68x_init() (10 ms after the soft reset) and while it polls for data. */
    void waitMicroseconds(const uint32_t period, void*)
    {
        delay((period + 999) / 1000);
    }

    /** Type of the com objects from firstComIndex on. */
    constexpr ComType ObjectTypes[BME688Item::ObjectCount] = {BYTE_2, BYTE_2, BYTE_2, BYTE_4, BIT_1};

    /** Oversampling and filter of the measurement in forced mode, as in the forced mode example of Bosch. */
    bme68x_conf measurementConfig()
    {
        bme68x_conf conf; // all fields set below
        conf.filter = BME68X_FILTER_OFF;
        conf.odr = BME68X_ODR_NONE;
        conf.os_hum = BME68X_OS_16X;
        conf.os_pres = BME68X_OS_1X;
        conf.os_temp = BME68X_OS_2X;
        return conf;
    }
} // namespace

BME688Item::BME688Item(uint8_t firstComIndex, BME688Config* config, GenericItem* nextItem, uint16_t& objRamPointer) :
    GenericItem(firstComIndex, nextItem),
    config(config)
{
    dev.intf = BME68X_I2C_INTF;
    dev.intf_ptr = &config->Address;
    dev.read = readRegisters;
    dev.write = writeRegisters;
    dev.delay_us = waitMicroseconds;
    dev.amb_temp = AmbientTemperature;
    offset = static_cast<int16_t>(dpt9ToFloat(bigEndian(static_cast<uint16_t>(config->Offset))));

    for (int i = 0; i < ObjectCount; i++)
    {
        HelperFunctions::setComObjPtr(comObjects, firstComIndex + i, ObjectTypes[i], objRamPointer);
    }
}

void BME688Item::Loop(const uint32_t now, int)
{
    if (static_cast<int32_t>(now - nextAction) < 0)
    {
        return; // not yet, also across the overflow of millis()
    }

    switch (state)
    {
        case State::Init:
            init(now);
            break;
        case State::Start:
            start(now);
            break;
        case State::Read:
            read(now);
            break;
    }
}

uint16_t BME688Item::bigEndian(const uint16_t field)
{
    return __builtin_bswap16(field);
}

__attribute__((noinline)) int BME688Item::hundredths(const float value)
{
    const float scaled = value * 100.0f;
    if (scaled < 0.0f)
    {
        return static_cast<int>(scaled - 0.5f);
    }
    return static_cast<int>(scaled + 0.5f);
}

void BME688Item::init(const uint32_t now)
{
    bme68x_conf conf = measurementConfig();
    bme68x_heatr_conf heater{};
    heater.enable = BME68X_ENABLE;
    heater.heatr_temp = bigEndian(config->HeaterTemp);
    heater.heatr_dur = bigEndian(config->HeaterDuration);

    if ((bme68x_init(&dev) != BME68X_OK) || (bme68x_set_conf(&conf, &dev) != BME68X_OK) ||
        (bme68x_set_heatr_conf(BME68X_FORCED_MODE, &heater, &dev) != BME68X_OK))
    {
        fail(now);
        return;
    }
    measureMs =
            static_cast<uint16_t>(bme68x_get_meas_dur(BME68X_FORCED_MODE, &conf, &dev) / 1000 + heater.heatr_dur + 1);
    state = State::Start;
    nextAction = now;
}

void BME688Item::start(const uint32_t now)
{
    if (bme68x_set_op_mode(BME68X_FORCED_MODE, &dev) != BME68X_OK)
    {
        fail(now);
        return;
    }
    state = State::Read;
    nextAction = now + measureMs;
}

void BME688Item::read(const uint32_t now)
{
    bme68x_data data; // fetch() fills it
    if (!fetch(data))
    {
        fail(now);
        return;
    }
    setError(false);
    publish(data);
    state = State::Start;
    nextAction = now + delayMs();
}

void BME688Item::fail(const uint32_t now)
{
    setError(true);
    uint32_t wait = delayMs();
    if (wait < RetryMs)
    {
        wait = RetryMs;
    }
    state = State::Init;
    nextAction = now + wait;
}

__attribute__((noinline)) bool BME688Item::fetch(bme68x_data& data)
{
    uint8_t count = 0;
    return (bme68x_get_data(BME68X_FORCED_MODE, &data, &count, &dev) == BME68X_OK) && (count > 0);
}

void BME688Item::publish(const bme68x_data& data)
{
    comObjects->objectWriteFloat(firstComIndex + TemperatureObject, hundredths(data.temperature) + offset);
    comObjects->objectWriteFloat(firstComIndex + HumidityObject, hundredths(data.humidity));
    comObjects->objectWriteFloat(firstComIndex + PressureObject, hundredths(data.pressure));

    constexpr uint8_t GasValid = BME68X_GASM_VALID_MSK | BME68X_HEAT_STAB_MSK;
    if ((data.status & GasValid) == GasValid)
    {
        comObjects->objectWrite(firstComIndex + GasObject, reinterpret_cast<const uint8_t*>(&data.gas_resistance));
    }
}

void BME688Item::setError(const bool failed)
{
    const uint8_t value = static_cast<uint8_t>(failed);
    if (value == error)
    {
        return;
    }
    error = value;
    comObjects->objectWrite(firstComIndex + ErrorObject, value);
}

uint32_t BME688Item::delayMs() const
{
    return bigEndian(config->Delay) * 1000u;
}
