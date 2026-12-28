cmake_minimum_required(VERSION 3.28)

# Host unit tests of the in16-bim112 application logic (Catch2), the CMake counterpart of the
# MCUXpresso project in this directory (.cproject/.project). Modelled on the out8-bcu1-test
# project. The application is compiled from sensors/binary-inputs/in16-bim112 without change,
# as linked source folder in the MCUXpresso project.
project(in16-bim112-test LANGUAGES CXX)

# Common part of the host tests: sblib, Catch, sblib-test_<arch>, architecture, TARGET
include(${CMAKE_CURRENT_SOURCE_DIR}/../../../common/host_test.cmake)

set(IN16_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../sensors/binary-inputs/in16-bim112" CACHE PATH "Path to the in16-bim112 application")

foreach(_required_dir
        "${IN16_APP_DIR}/src"
        "${IN16_APP_DIR}/inc")
    if(NOT EXISTS "${_required_dir}")
        message(FATAL_ERROR "Directory not found: ${_required_dir}.")
    endif()
endforeach()

# Test sources of this directory
set(IN16_TEST_SRC
    src/in16.h
    src/fixture.cpp
    src/app_fixture.cpp
    src/main.cpp
    src/in16_ets_image.cpp
    src/in16_device.h
    src/in16_device.cpp
    src/catalog_switch.cpp
    src/catalog_short_long.cpp
    src/catalog_dim.cpp
    src/catalog_blind.cpp
    src/catalog_counter.cpp
    src/catalog_logic.cpp
    src/catalog_lock.cpp
    src/catalog_startup.cpp
)

# Application sources, as in the MCUXpresso project: all sources of the application folder.
# src/app_in.cpp is compiled by src/app_fixture.cpp.
set(IN16_APP_SRC
    ${IN16_APP_DIR}/src/app_main.cpp
    ${IN16_APP_DIR}/src/channel.cpp
    ${IN16_APP_DIR}/src/counter.cpp
    ${IN16_APP_DIR}/src/dimmer.cpp
    ${IN16_APP_DIR}/src/input.cpp
    ${IN16_APP_DIR}/src/jalo.cpp
    ${IN16_APP_DIR}/src/ledoutput.cpp
    ${IN16_APP_DIR}/src/logic.cpp
    ${IN16_APP_DIR}/src/scene.cpp
    ${IN16_APP_DIR}/src/spi_input.cpp
    ${IN16_APP_DIR}/src/switch.cpp
)

host_test_add_executable(${TARGET}
    ${HOST_TEST_SCENARIO_SOURCES}
    ${IN16_TEST_SRC}
    ${IN16_APP_SRC}
)

target_include_directories(${TARGET} PRIVATE
    ${IN16_APP_DIR}/inc
    ${IN16_APP_DIR}/src
)

# Build variables of the MCUXpresso project: __LPC11XX__. The test project sets no NUM_INPUTS,
# which the application needs since 9f362b37; the test cases configure 16 channels, so use
# the variant BI16_TS_ARM of the application (TS_ARM, NUM_INPUTS=16).
target_compile_definitions(${TARGET} PRIVATE
    __LPC11XX__
    TS_ARM
    NUM_INPUTS=16
)

host_test_add_cases(${TARGET} in16
    "Scenario: Set A of the ETS images runs with the group addresses of the ETS project"
    "Scenario: Set B of the ETS images runs with the group addresses of the ETS project"
    "Scenario: Set C of the ETS images runs with the group addresses of the ETS project"
    "Scenario: Set D of the ETS images runs with the group addresses of the ETS project"
    "Scenario: Set E of the ETS images runs with the group addresses of the ETS project"
    "Scenario: Set F of the ETS images runs with the group addresses of the ETS project"
    "Scenario: Set G of the ETS images runs with the group addresses of the ETS project"
)

# Variant BI8_2TE_SPI of the application (SPI_IO_2TE, NUM_INPUTS=8): the 8 inputs come by SPI from the shift register
# of the 2TE board, the LEDs of the 2TE LED board show them. src/spi_2te_board.cpp models both boards and defines the
# members of the class SPI the application uses, in place of sblib/src/spi.cpp.
set(TARGET_2TE_SPI ${PROJECT_NAME}_2te_spi_${SBLIB_ARCHITECTURE})

host_test_add_executable(${TARGET_2TE_SPI}
    ${HOST_TEST_SCENARIO_SOURCES}
    src/in16.h
    src/fixture.cpp
    src/app_fixture.cpp
    src/main.cpp
    src/spi_2te_board.h
    src/spi_2te_board.cpp
    src/in16_spi_device.h
    src/in16_spi_device.cpp
    src/catalog_spi_input.cpp
    ${IN16_APP_SRC}
)

target_include_directories(${TARGET_2TE_SPI} PRIVATE
    ${IN16_APP_DIR}/inc
    ${IN16_APP_DIR}/src
)

target_compile_definitions(${TARGET_2TE_SPI} PRIVATE
    __LPC11XX__
    SPI_IO_2TE
    NUM_INPUTS=8
)

host_test_add_cases(${TARGET_2TE_SPI} in16_2te_spi
    "Scenario: SPI-01 every read of the shift register follows a pulse on its latch"
    "Scenario: SPI-02 each bit of the shift register switches its own channel"
    "Scenario: SPI-03 the LEDs show the inputs just read"
    "Scenario: SPI-04 the inputs read by SPI are debounced"
    "Scenario: SPI-05 inputs that are 1 at power-up send nothing after the start"
    "Scenario: SPI-06 the inputs are read during the start-up time"
)
