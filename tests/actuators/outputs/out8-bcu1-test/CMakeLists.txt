cmake_minimum_required(VERSION 3.28)

# Host unit tests of the out8-bcu1 application logic (Catch2), the CMake counterpart of the
# MCUXpresso project in this directory (.cproject/.project). Modelled on the host test projects
# of the sblib (test/lib-test-cases). The application is compiled from
# actuators/outputs/out8-bcu1 without change, as linked source folder in the MCUXpresso project.
project(out8-bcu1-test LANGUAGES CXX)

# Common part of the host tests: sblib, Catch, sblib-test_<arch>, architecture, TARGET
include(${CMAKE_CURRENT_SOURCE_DIR}/../../../common/host_test.cmake)

set(OUT8_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../actuators/outputs/out8-bcu1" CACHE PATH "Path to the out8-bcu1 application")
set(SB_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../common" CACHE PATH "Path to the incubation 'common' directory")

foreach(_required_dir
        "${OUT8_APP_DIR}/src"
        "${OUT8_APP_DIR}/inc"
        "${SB_COMMON_DIR}/hand-actuation")
    if(NOT EXISTS "${_required_dir}")
        message(FATAL_ERROR "Directory not found: ${_required_dir}.")
    endif()
endforeach()

# Test sources of this directory
set(OUT8_TEST_SRC
    src/out8.h
    src/fixture.cpp
    src/main.cpp
    src/out8.cpp
    src/out8_device.h
    src/out8_device.cpp
    src/catalog_basic.cpp
    src/catalog_timing.cpp
    src/catalog_logic.cpp
    src/catalog_forced.cpp
    src/catalog_startup.cpp
    src/out8_config_ets_image.cpp
    src/catalog_ets_image.cpp
    src/simple.cpp
    src/special.cpp
    src/out8_scenario.h
    src/out8_scenario.cpp
    src/time_function_logic.cpp
    src/timed_function.cpp
    src/bus_voltage_return.cpp
    src/forced_positioning.cpp
    src/switch_on_delay.cpp
    src/stopped_delay.cpp
    src/logic_truth_table.cpp
)

# Application sources, as in the MCUXpresso project: all sources of the application except the LPC
# start-up code of the sblib (lpc11xx/startup_lpc11xx.cpp, lpc11xx/libc_stubs.cpp), plus the linked folder
# common/hand-actuation
set(OUT8_APP_SRC
    ${OUT8_APP_DIR}/src/app_main.cpp
    ${OUT8_APP_DIR}/src/app_out8.cpp
    ${OUT8_APP_DIR}/src/outputs.cpp
    ${OUT8_APP_DIR}/src/outputsBiStable.cpp
    ${SB_COMMON_DIR}/hand-actuation/hand_actuation.cpp
)

host_test_add_executable(${TARGET}
    ${OUT8_TEST_SRC}
    ${HOST_TEST_SCENARIO_SOURCES}
    ${OUT8_APP_SRC}
)

target_include_directories(${TARGET} PRIVATE
    ${OUT8_APP_DIR}/inc
    ${OUT8_APP_DIR}/src
    ${SB_COMMON_DIR}/hand-actuation
)

# Build variables of the MCUXpresso project: num_outputs=OUT8, no BI_STABLE, HAND_ACTUATION or BUSFAIL
target_compile_definitions(${TARGET} PRIVATE
    OUT8
    BCU_TYPE=10
    __LPC11XX__
)

# Every application case is now checked directly, including Logic.
host_test_add_cases(${TARGET} out8
    "OUT8 - Locking"
    "OUT8 - Logic"
    "OUT8 - Simple"
    "OUT8 - Simple Inverted"
    "OUT8 - Simple Delay"
    "OUT8 - Simple Timed"
    "OUT8 - Logic behind the switch-on delay"
    "OUT8 - Logic behind the timed function"
    "OUT8 - Switch-off during the switch-on delay"
    "OUT8 - Opener after bus voltage return"
    "OUT8 - Feedback after bus voltage return"
    "OUT8 - Logic after bus voltage return"
    "OUT8 - Forced positioning after the timed function"
    "OUT8 - Switch-on delay runs once"
    "OUT8 - Logic truth table"
    "OUT8 - A running delay ends with the case"
)

# The same application with bus voltage monitoring (build variable BUSFAIL): the monitor and the bus fail storage of
# common/bus_voltage run on the emulated ADC and flash. The probes wrap functions the application calls in other
# objects (busfail/busfail_device.cpp). The sources are outside src/, which the MCUXpresso project compiles.
set(TARGET_BUSFAIL out8-bcu1-busfail-test_${SBLIB_ARCHITECTURE})

foreach(_required_dir
        "${SB_COMMON_DIR}/bus_voltage")
    if(NOT EXISTS "${_required_dir}")
        message(FATAL_ERROR "Directory not found: ${_required_dir}.")
    endif()
endforeach()

set(OUT8_BUSFAIL_TEST_SRC
    src/out8.h
    src/fixture.cpp
    src/main.cpp
    src/out8.cpp
    src/out8_scenario.h
    src/out8_scenario.cpp
    busfail/busfail_device.h
    busfail/busfail_device.cpp
    busfail/failure_while_switching.cpp
)

host_test_add_executable(${TARGET_BUSFAIL}
    ${OUT8_BUSFAIL_TEST_SRC}
    busfail/bus_voltage_failure.cpp
    ${HOST_TEST_SCENARIO_SOURCES}
    ${OUT8_APP_SRC}
    ${SB_COMMON_DIR}/bus_voltage/bus_voltage.cpp
    ${SB_COMMON_DIR}/bus_voltage/app_nov_settings.cpp
)

# The same with bistable relays (build variable BI_STABLE, as o8_4t_bf_ha_bi without HAND_ACTUATION), only with the
# cases of busfail/failure_while_switching.cpp: they watch the relay driver pins, the other cases read the contacts of
# monostable relays.
set(TARGET_BUSFAIL_BI out8-bcu1-busfail-bi-test_${SBLIB_ARCHITECTURE})

host_test_add_executable(${TARGET_BUSFAIL_BI}
    ${OUT8_BUSFAIL_TEST_SRC}
    ${HOST_TEST_SCENARIO_SOURCES}
    ${OUT8_APP_SRC}
    ${SB_COMMON_DIR}/bus_voltage/bus_voltage.cpp
    ${SB_COMMON_DIR}/bus_voltage/app_nov_settings.cpp
)

foreach(_target ${TARGET_BUSFAIL} ${TARGET_BUSFAIL_BI})
    target_include_directories(${_target} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/busfail
        ${OUT8_APP_DIR}/inc
        ${OUT8_APP_DIR}/src
        ${SB_COMMON_DIR}/hand-actuation
        ${SB_COMMON_DIR}/bus_voltage
        ${SBLIB_TEST_PATH}/cpu-emu
    )

    target_compile_definitions(${_target} PRIVATE
        OUT8
        BCU_TYPE=10
        __LPC11XX__
        BUSFAIL
    )

    foreach(_wrapped
            _ZN18NonVolatileSetting13RecallAppDataEPhj
            _ZN18NonVolatileSetting13StoreApplDataEPhj
            _ZN4BCU15beginEiii
            _ZN3Bus5beginEt
            _ZN7BcuBase15stopImmediatelyEv
            _ZN7Outputs5beginEjjj
            _ZN10BusVoltage6enableEv
            _ZN10ComObjects12_objectWriteEiji)
        target_link_options(${_target} PRIVATE "-Wl,--wrap=${_wrapped}")
    endforeach()
endforeach()

target_compile_definitions(${TARGET_BUSFAIL_BI} PRIVATE BI_STABLE)

host_test_add_cases(${TARGET_BUSFAIL} out8_busfail
    "OUT8 BUSFAIL - Cold start reports no return"
    "OUT8 BUSFAIL - Failure and return restore the relays"
    "OUT8 BUSFAIL - Return without start delay"
    "OUT8 BUSFAIL - The ADC interrupt only reports the return"
    "OUT8 BUSFAIL - Failure before the return is taken up"
    "OUT8 BUSFAIL - A falling voltage defers the return"
    "OUT8 BUSFAIL - Failure during the start"
    "OUT8 BUSFAIL - Failure at the relay release"
    "OUT8 BUSFAIL - Failure and return during the cold start"
    "OUT8 BUSFAIL - Cold start without bus voltage"
    "OUT8 BUSFAIL - Short dips"
    "OUT8 BUSFAIL - Damaged stored relay state"
    "OUT8 BUSFAIL - Late main loop"
    "OUT8 BUSFAIL - Feedback at the cold start"
    "OUT8 BUSFAIL - Feedback after the return"
    "OUT8 BUSFAIL - Failure before the relay release sends no feedback"
    "OUT8 BUSFAIL - Failure in the pause between two outputs"
    "OUT8 BUSFAIL - Failure before an output is switched"
)

host_test_add_cases(${TARGET_BUSFAIL_BI} out8_busfail_bi
    "OUT8 BUSFAIL - Failure in the pause between two outputs"
    "OUT8 BUSFAIL - Failure before an output is switched"
)
