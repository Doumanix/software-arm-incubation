cmake_minimum_required(VERSION 3.28)

# Host test of ScenarioDevice of the common base (Catch2), with a minimal BCU1 application of its own.
# Covers what no application test project uses yet, at first the group write with several data bytes,
# and the EEPROM image text format with its example file in images/.
project(scenario-test LANGUAGES CXX)

# Common part of the host tests: sblib, Catch, sblib-test_<arch>, architecture, TARGET
include(${CMAKE_CURRENT_SOURCE_DIR}/../host_test.cmake)

host_test_add_executable(${TARGET}
    ${HOST_TEST_SCENARIO_SOURCES}
    src/main.cpp
    src/test_app.h
    src/test_app.cpp
    src/scenario_device_test.cpp
    src/eeprom_image_test.cpp
)

target_compile_definitions(${TARGET} PRIVATE
    __LPC11XX__
)

host_test_add_cases(${TARGET} scenario
    "Scenario: A 2 byte object receives a DPT 9 value"
    "Scenario: A 2 byte object with the update flag takes a group response"
    "Scenario: An EEPROM image is read from a text file"
    "Scenario: The group address of an object comes from the BCU1 tables of an image"
    "Scenario: The group address of an object comes from the MASK0701 tables an image points to"
    "Scenario: A format error of an EEPROM image names the line"
)
