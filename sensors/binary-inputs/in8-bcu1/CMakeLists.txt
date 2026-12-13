cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(in8-bcu1 LANGUAGES C CXX VERSION 1.11)

# Common part of the LPC11xx apps: sblib, CMSIS_CORE_LPC11xx, lpc11xx_firmware.cmake, definitions
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/lpc11xx_app.cmake)

# Build options
option(APP_BUILD_FLASHSTART
    "Additionally build the Release variants for use with the Selfbus bootloader" ON)
set(APP_FLASHSTART_ADDRESS "0x3000" CACHE STRING
    "Application start address when used with the Selfbus bootloader")
# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project
# (MFlash64 = 0xF000)
set(APP_FLASH_END "0xF000" CACHE STRING
    "End of the flash area usable for code (start of the UserEeprom sector)")
set(APP_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (sw_version of the MCUXpresso project)")

include(in8-bcu1.cmake)

# Definitions for all variants (as in the MCUXpresso build configurations)
set(APP_COMMON_DEFINES
    ${SB_LPC11XX_APP_DEFINES}
    CPP_USE_HEAP
)

# One firmware target per configuration of the MCUXpresso project (sb_lpc11xx_add_app_variant() in
# lpc11xx/lpc11xx_firmware.cmake), artifacts
# in8-bcu1[_Flashstart_<address>]_v<version>.axf (+ .map, .hex, .bin):
# standalone from 0x0, Debug and Release (target in8-bcu1_all), and with APP_BUILD_FLASHSTART for
# the Selfbus bootloader from APP_FLASHSTART_ADDRESS, Release only (target in8-bcu1_flashstart)
set(_args
    FLASH_END ${APP_FLASH_END}
    VERSION ${APP_SW_VERSION}
    SOURCES ${IN8_BCU1_SRC}
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
    DEFINES ${APP_COMMON_DEFINES}
    LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
)
sb_lpc11xx_add_app_variant("" ${_args})
if(APP_BUILD_FLASHSTART)
    sb_lpc11xx_add_app_variant("" ${_args} FLASH_START ${APP_FLASHSTART_ADDRESS})
endif()
