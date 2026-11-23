/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 3 as
 *  published by the Free Software Foundation.
 */

#ifndef BME688ITEM_H_
#define BME688ITEM_H_

#include <GenericItem.h>
#include <BME688Config.h>

#include "../src/bme68x/bme68x.h"

/**
 * @brief Bosch BME688 at the I2C bus: temperature, humidity, pressure and gas resistance in forced mode with one
 *        heater step, through the Bosch BME68x Sensor API (src/bme68x, floating point output, no BSEC, no IAQ).
 *
 * @details Loop() runs one step at a time and waits with the time of the next step, not in the loop:
 *          initialize and configure the sensor, start a measurement, read it after its duration, wait the configured
 *          delay, start the next one. A failed step sets the error object and starts again with the initialization
 *          after the delay, at least after one second.
 *
 *          The Bosch API waits itself through dev.delay_us (BME68X_PERIOD_POLL and BME68X_PERIOD_RESET, 10 ms each):
 *          bme68x_init() 10 ms after the soft reset; bme68x_get_data() up to 5 x 10 ms = 50 ms if the measurement
 *          has no new data (then the step fails); bme68x_set_op_mode() 10 ms per round while the sensor is not in
 *          sleep mode (after a measurement in forced mode it is).
 *
 *          Com objects from firstComIndex on: temperature (DPT 9.001, with the offset), humidity (DPT 9.007),
 *          pressure (DPT 9.006, Pa), gas resistance (DPT 14.060, Ohm; only sent with a valid gas measurement on a
 *          stable heater) and error (DPT 1.005, sent when it changes).
 */
class BME688Item : public GenericItem
{
public:
    BME688Item(uint8_t firstComIndex, BME688Config* config, GenericItem* nextItem, uint16_t& objRamPointer);
    ~BME688Item() = default;

    void Loop(uint32_t now, int updatedObjectNo) override;
    int ConfigLength() override { return sizeof(BME688Config); }
    int ComObjCount() override { return ObjectCount; }

    /**
     * @brief Value of a 16 bit field of BME688Config, which ETS writes with the high byte first.
     *
     * @param field The field as it is in the memory of the LPC.
     * @return The value.
     */
    [[nodiscard]] static uint16_t bigEndian(uint16_t field);

    /**
     * @brief A value in 1/100, rounded to the nearest, as ComObjects::objectWriteFloat() takes it.
     *
     * @param value The value.
     * @return value * 100, rounded half away from zero.
     */
    [[nodiscard]] static int hundredths(float value);

    static constexpr int TemperatureObject = 0; //!< offset of the temperature object, DPT 9.001
    static constexpr int HumidityObject = 1;    //!< offset of the humidity object, DPT 9.007
    static constexpr int PressureObject = 2;    //!< offset of the pressure object, DPT 9.006
    static constexpr int GasObject = 3;         //!< offset of the gas resistance object, DPT 14.060
    static constexpr int ErrorObject = 4;       //!< offset of the error object, DPT 1.005
    static constexpr int ObjectCount = 5;       //!< number of com objects

    static constexpr uint32_t RetryMs = 1000; //!< shortest wait after a failed step

protected:
    /** @brief Step of the state machine in Loop(). */
    enum class State : uint8_t
    {
        Init,  //!< initialize and configure the sensor
        Start, //!< start a measurement in forced mode
        Read,  //!< read the measurement
    };

    void init(uint32_t now);
    void start(uint32_t now);
    void read(uint32_t now);
    void fail(uint32_t now);

    /**
     * @brief Read the data of a forced measurement, in a function of its own: the stack frame of
     *        bme68x_get_data() must not lie below the com object calls of publish().
     *
     * @param data Data of the measurement.
     * @return true if the sensor delivered new data.
     */
    bool fetch(bme68x_data& data);

    /** @brief Write the values of a measurement into the com objects. */
    void publish(const bme68x_data& data);

    /** @brief Send the error object if its value changes. */
    void setError(bool failed);

    [[nodiscard]] uint32_t delayMs() const;

    static constexpr uint8_t ErrorUnknown = 0xFF; //!< error object not sent yet

    BME688Config* config;    //!< copy of the configuration on the heap
    bme68x_dev dev{};        //!< state of the Bosch API with the calibration data of the sensor
    int16_t offset;          //!< temperature offset in 1/100 °C
    uint32_t nextAction = 0; //!< millis() of the next step
    uint16_t measureMs = 0;  //!< duration of a measurement in forced mode with the heater step
    State state = State::Init;
    uint8_t error = ErrorUnknown; //!< last value of the error object, ErrorUnknown before the first one
};

#endif /* BME688ITEM_H_ */
