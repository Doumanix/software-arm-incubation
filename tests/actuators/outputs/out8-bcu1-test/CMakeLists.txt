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
    "OUT8 - Forced positioning after the timed function"
    "OUT8 - Switch-on delay runs once"
    "OUT8 - Logic truth table"
)
