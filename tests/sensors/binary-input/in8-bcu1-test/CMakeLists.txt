cmake_minimum_required(VERSION 3.28)

# Host unit tests of the in8-bcu1 application logic (Catch2), the CMake counterpart of the
# MCUXpresso project in this directory (.cproject/.project). Modelled on the out8-bcu1-test
# project. The application is compiled from sensors/binary-inputs/in8-bcu1 without change,
# as linked source folder in the MCUXpresso project.
project(in8-bcu1-test LANGUAGES CXX)

# Common part of the host tests: sblib, Catch, sblib-test_<arch>, architecture, TARGET
include(${CMAKE_CURRENT_SOURCE_DIR}/../../../common/host_test.cmake)

set(IN8_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../sensors/binary-inputs/in8-bcu1" CACHE PATH "Path to the in8-bcu1 application")

foreach(_required_dir
        "${IN8_APP_DIR}/src")
    if(NOT EXISTS "${_required_dir}")
        message(FATAL_ERROR "Directory not found: ${_required_dir}.")
    endif()
endforeach()

# Test sources of this directory
set(IN8_TEST_SRC
    src/in8.h
    src/direct_io_build.h
    src/fixture.cpp
    src/app_fixture.cpp
    src/main.cpp
    src/in8.cpp
    src/in8_device.h
    src/in8_device.cpp
    src/catalog_switch.cpp
    src/catalog_startup.cpp
    src/catalog_switch_lock.cpp
    src/catalog_dim.cpp
    src/catalog_blind.cpp
    src/catalog_dim_encoder.cpp
    src/dim.cpp
    src/dimenc.cpp
)

# Application sources, as in the MCUXpresso project: all sources of the application folder.
# src/app_in8.cpp is compiled by src/app_fixture.cpp.
set(IN8_APP_SRC
    ${IN8_APP_DIR}/src/app_main.cpp
    ${IN8_APP_DIR}/src/dimEncoder.cpp
    ${IN8_APP_DIR}/src/dimmer.cpp
    ${IN8_APP_DIR}/src/jalo.cpp
    ${IN8_APP_DIR}/src/switch.cpp
)

host_test_add_executable(${TARGET}
    ${HOST_TEST_SCENARIO_SOURCES}
    ${IN8_TEST_SRC}
    ${IN8_APP_SRC}
)

target_include_directories(${TARGET} PRIVATE
    ${IN8_APP_DIR}/src
)

# Build variables of the MCUXpresso project: BCU_TYPE=10, DIRECT_IO, __LPC11XX__
target_compile_definitions(${TARGET} PRIVATE
    BCU_TYPE=10
    DIRECT_IO
    __LPC11XX__
)

# app_main.cpp always selects IN8_24V_2TE, which does not build with DIRECT_IO (see src/direct_io_build.h)
set_source_files_properties(${IN8_APP_DIR}/src/app_main.cpp PROPERTIES
    COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/src/direct_io_build.h")

# The generated cases that agree with the in8 scenario catalogue (section 8); the catalogue scenarios run in the
# complete suite. "IN8 - Dim Encoder Locking" is a deviation of the product ([in8-abweichung]) and not listed here.
host_test_add_cases(${TARGET} in8
    "IN8 - Dimmer locking"
    "IN8 - Dim Encoder"
)
