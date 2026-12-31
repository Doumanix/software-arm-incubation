cmake_minimum_required(VERSION 3.28)

# Host tests of the rol-jal-bim112 with bus voltage monitoring (build variable BUSFAIL, variant 4ch_bf_ha), Catch2.
# The application is compiled from actuators/blind-shutter/rol-jal-bim112 without change. The monitor and the bus fail
# storage of common/bus_voltage run on the emulated ADC and flash, the user EEPROM of the MASK0701 in the emulated
# flash (UserEepromFlash). The probes wrap functions the application calls in other objects (src/roljal_device.cpp),
# which needs GNU ld.
project(rol-jal-bim112-test LANGUAGES CXX)

# Common part of the host tests: sblib, Catch, sblib-test_<arch>, architecture, TARGET
include(${CMAKE_CURRENT_SOURCE_DIR}/../../../common/host_test.cmake)

set(ROLJAL_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../actuators/blind-shutter/rol-jal-bim112" CACHE PATH "Path to the rol-jal-bim112 application")
set(SB_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../common" CACHE PATH "Path to the incubation 'common' directory")

foreach(_required_dir
        "${ROLJAL_APP_DIR}/src"
        "${SB_COMMON_DIR}/hand-actuation"
        "${SB_COMMON_DIR}/bus_voltage")
    if(NOT EXISTS "${_required_dir}")
        message(FATAL_ERROR "Directory not found: ${_required_dir}.")
    endif()
endforeach()

set(ROLJAL_TEST_SRC
    src/main.cpp
    src/roljal_device.h
    src/roljal_device.cpp
    src/bus_voltage_failure.cpp
    src/motor_operation.cpp
)

# Application sources as in the CMake project of the application, without the LPC start-up code
set(ROLJAL_APP_SRC
    ${ROLJAL_APP_DIR}/src/app-rol-jal.cpp
    ${ROLJAL_APP_DIR}/src/app_main.cpp
    ${ROLJAL_APP_DIR}/src/blind.cpp
    ${ROLJAL_APP_DIR}/src/channel.cpp
    ${ROLJAL_APP_DIR}/src/shutter.cpp
    ${SB_COMMON_DIR}/hand-actuation/hand_actuation.cpp
    ${SB_COMMON_DIR}/bus_voltage/app_nov_settings.cpp
    ${SB_COMMON_DIR}/bus_voltage/bus_voltage.cpp
)

host_test_add_executable(${TARGET}
    ${ROLJAL_TEST_SRC}
    ${HOST_TEST_SCENARIO_SOURCES}
    ${ROLJAL_APP_SRC}
)

target_include_directories(${TARGET} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${ROLJAL_APP_DIR}/src
    ${SB_COMMON_DIR}/hand-actuation
    ${SB_COMMON_DIR}/bus_voltage
    ${SBLIB_TEST_PATH}/cpu-emu
)

target_compile_definitions(${TARGET} PRIVATE
    CHANNEL_COUNT=4
    BUSFAIL
    HAND_ACTUATION
    __LPC11XX__
)

foreach(_wrapped
        _ZN18NonVolatileSetting13RecallAppDataEPhj
        _ZN18NonVolatileSetting13StoreApplDataEPhj
        _ZN4BCU25beginEiii
        _ZN3Bus5beginEt
        _ZN7BcuBase15stopImmediatelyEv
        _Z15initApplicationPsS_
        _ZN7Channel7initPWMEi
        _ZN10BusVoltage6enableEv)
    target_link_options(${TARGET} PRIVATE "-Wl,--wrap=${_wrapped}")
endforeach()

host_test_add_cases(${TARGET} roljal_busfail
    "ROL-JAL BUSFAIL - Cold start reports no return"
    "ROL-JAL BUSFAIL - Failure and return restore the positions"
    "ROL-JAL BUSFAIL - Motor order after the return"
    "ROL-JAL BUSFAIL - Short dips"
    "ROL-JAL BUSFAIL - Damaged stored positions"
    "ROL-JAL BUSFAIL - The ADC interrupt only reports the return"
    "ROL-JAL BUSFAIL - Failure before the return is taken up"
    "ROL-JAL BUSFAIL - A falling voltage defers the return"
    "ROL-JAL BUSFAIL - Failure during the start"
    "ROL-JAL BUSFAIL - No motor order before the release"
    "ROL-JAL BUSFAIL - Failure at the release"
    "ROL-JAL BUSFAIL - Failure and return during the cold start"
    "ROL-JAL BUSFAIL - Cold start without bus voltage"
    "ROL-JAL BUSFAIL - Late main loop"
    "ROL-JAL BUSFAIL - Both loops sleep during a failure"
    "ROL-JAL BUSFAIL - Relays off while stopped"
    "ROL-JAL - Central down for all channels"
    "ROL-JAL - Reversing pause and step of a shutter"
    "ROL-JAL - Extension with different travel times up and down"
)
