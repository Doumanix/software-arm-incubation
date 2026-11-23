set(MULTISENSORAKTOR_SRC
    inc/ARMPinConfig.h
    inc/ARMPinItem.h
    inc/BME688Config.h
    inc/BME688Item.h
    inc/CCS811Config.h
    inc/CCS811Item.h
    inc/ConfigMemory.h
    inc/CounterPin.h
    inc/CounterPinConfig.h
    inc/DeviceConfig.h
    inc/DHTConfig.h
    inc/DHTPin.h
    inc/DummyPin.h
    inc/GenericItem.h
    inc/GenericPin.h
    inc/HelperFunctions.h
    inc/InputPin.h
    inc/InputPinConfig.h
    inc/OutputPin.h
    inc/OutputPinConfig.h
    inc/PCA9555DConfig.h
    inc/PCA9555DItem.h
    inc/PWMPin.h
    inc/PWMPinConfig.h
    inc/SGP4xItem.h
    inc/SHT2xItem.h
    inc/SHT4xItem.h
    inc/TempHumSensorConfig.h
    src/app_main.cpp
    src/ARMPinItem.cpp
    src/BME688Item.cpp
    src/bme68x/bme68x.c
    src/bme68x/bme68x.h
    src/bme68x/bme68x_defs.h
    src/CCS811Item.cpp
    src/CounterPin.cpp
    src/DHTPin.cpp
    src/DummyPin.cpp
    src/GenericItem.cpp
    src/GenericPin.cpp
    src/HelperFunctions.cpp
    src/InputPin.cpp
    src/OutputPin.cpp
    src/PCA9555DItem.cpp
    src/PWMPin.cpp
    src/PwmController.cpp
    src/SGP4xItem.cpp
    src/SHT2xItem.cpp
    src/SHT4xItem.cpp
)

# The Bosch BME68x Sensor API (src/bme68x/README.md) also with -Os in Debug: with -O0 the Debug image would not fit
# below the flash end. The IDE project does the same with the optimization of the C compiler in Debug, the only C
# source of the application.
set_source_files_properties(src/bme68x/bme68x.c PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:-Os>")
