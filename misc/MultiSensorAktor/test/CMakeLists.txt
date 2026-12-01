cmake_minimum_required(VERSION 3.28)

# Unit tests of the MultiSensorAktor on the host (x64), with the CPU emulation and Catch of the sblib repository.
# The emulated registers are plain memory: the tests drive timers and GPIO by hand, see README.md.
project(MultiSensorAktor-test LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Path to the sblib repository, as in the CMakeLists.txt of the application: the submodule software-arm-lib
set(SB_PATH_TO_SBLIB_REPO "../../../software-arm-lib" CACHE PATH
    "Path to the sblib repository (e.g. /home/user/sblib), absolute or relative to this directory.")
cmake_path(ABSOLUTE_PATH SB_PATH_TO_SBLIB_REPO BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} NORMALIZE OUTPUT_VARIABLE SBLIB_REPO)

set(SBLIB_ARCHITECTURE "x64" CACHE STRING "Architecture of the host build (only x64)")
set(CATCH_PATH ${SBLIB_REPO}/Catch CACHE PATH "Path to the Catch project")
set(SBLIB_PATH ${SBLIB_REPO}/sblib CACHE PATH "Path to the sblib")
set(SBLIB_TEST_PATH ${SBLIB_REPO}/test/sblib CACHE PATH "Path to the sblib-test project (CPU emulation)")
if (NOT EXISTS "${SBLIB_TEST_PATH}")
    message(FATAL_ERROR "sblib-test project not found. Check setting of SB_PATH_TO_SBLIB_REPO (${SBLIB_REPO})")
endif()
if(NOT SBLIB_ARCHITECTURE STREQUAL "x64")
    message(FATAL_ERROR "Only SBLIB_ARCHITECTURE x64 is supported, not ${SBLIB_ARCHITECTURE}")
endif()

# Backend of the user EEPROM as in the CMakeLists.txt of the application; the chip variants compile the sources with
# MSA_USER_EEPROM_SPI (ARMPinItem::Reserved() keeps SSP1 off the configuration)
set(MSA_USER_EEPROM "flash" CACHE STRING "Backend of the user EEPROM: flash, M95512R or MB85RS256B")
set_property(CACHE MSA_USER_EEPROM PROPERTY STRINGS "flash" "M95512R" "MB85RS256B")
if(MSA_USER_EEPROM STREQUAL "flash")
    set(_userEepromDefine "")
elseif(MSA_USER_EEPROM STREQUAL "M95512R")
    set(_userEepromDefine MSA_USER_EEPROM_SPI=SPI_EEPROM_M95512R)
elseif(MSA_USER_EEPROM STREQUAL "MB85RS256B")
    set(_userEepromDefine MSA_USER_EEPROM_SPI=SPI_FRAM_MB85RS256B)
else()
    message(FATAL_ERROR "MSA_USER_EEPROM must be flash, M95512R or MB85RS256B, not ${MSA_USER_EEPROM}")
endif()

include(CTest)

# Only what the test target needs (sblib_x64, sblib-test_x64) is built
add_subdirectory(${SBLIB_TEST_PATH} sblib-test_x64 EXCLUDE_FROM_ALL)

set(MSA_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(TARGET_X64 ${PROJECT_NAME}_x64)
add_executable(${TARGET_X64}
    src/main.cpp
    src/test_arm_pin_item.cpp
    src/test_bme688_item.cpp
    src/test_com_object_layout.cpp
    src/test_config_memory.cpp
    src/test_output_pin.cpp
    src/test_pwm_controller.cpp
    src/test_pwm_pin.cpp
    ${MSA_DIR}/src/ARMPinItem.cpp
    ${MSA_DIR}/src/BME688Item.cpp
    ${MSA_DIR}/src/bme68x/bme68x.c
    ${MSA_DIR}/src/DHTPin.cpp
    ${MSA_DIR}/src/GenericItem.cpp
    ${MSA_DIR}/src/GenericPin.cpp
    ${MSA_DIR}/src/HelperFunctions.cpp
    ${MSA_DIR}/src/InputPin.cpp
    ${MSA_DIR}/src/OutputPin.cpp
    ${MSA_DIR}/src/PWMPin.cpp
    ${MSA_DIR}/src/PwmController.cpp
)
target_include_directories(${TARGET_X64} PRIVATE
    ${MSA_DIR}/inc
    ${CATCH_PATH}/inc
    ${SBLIB_PATH}/inc
    ${SBLIB_TEST_PATH}/inc
    ${SBLIB_TEST_PATH}/cpu-emu
)
target_compile_definitions(${TARGET_X64} PRIVATE
    IAP_EMULATION
    __LPC11XX__
    ${_userEepromDefine}
)
target_compile_options(${TARGET_X64} PRIVATE -m64 -Wall -Wextra -Wno-unused-parameter -g3 $<$<CONFIG:Debug>:-O0>)
target_link_options(${TARGET_X64} PRIVATE -m64)
# The emulated registers (sblib-test) and the sblib refer to each other
target_link_libraries(${TARGET_X64} "$<LINK_GROUP:RESCAN,sblib-test_x64,sblib_x64>")

add_test(NAME ${TARGET_X64} COMMAND ${TARGET_X64})
