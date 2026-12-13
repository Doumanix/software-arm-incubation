cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(4sense-bcu1 LANGUAGES C CXX VERSION 1.10)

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

include(4sense-bcu1.cmake)
# Absolute paths as before with file(GLOB): src/params.h is also the OUTPUT of the knx2header
# command below
list(TRANSFORM 4SENSE_BCU1_SRC PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
# Serial logger (serPrintf()) of the sblib repository, as the MCUXpresso project "logger" (-llogger)
sb_lpc11xx_add_logger()

# Definitions for all variants (as in the MCUXpresso build configurations)
set(APP_COMMON_DEFINES
    ${SB_LPC11XX_APP_DEFINES}
    $<$<CONFIG:Debug>:LOGGING>
    $<$<NOT:$<CONFIG:Debug>>:LOGGING_DISABLED>
)

# Build variants of the MCUXpresso project (name = configuration name without Debug/Release)
#   4TE: 4TE controller (build variable controller_type = TE4), TS_ARM: TS_ARM controller
#   Format: "<name>|<define>,<define>,..."
set(APP_VARIANTS
    "4TE|TE4"
    "TS_ARM|TS_ARM"
)

# One firmware target per configuration of the MCUXpresso project (sb_lpc11xx_add_app_variant() in
# lpc11xx/lpc11xx_firmware.cmake), artifacts
# 4sense-bcu1_<variant>[_Flashstart_<address>]_v<version>.axf (+ .map, .hex, .bin):
# standalone from 0x0, Debug and Release (target 4sense-bcu1_all), and with APP_BUILD_FLASHSTART for
# the
# Selfbus bootloader from APP_FLASHSTART_ADDRESS, Release only (target 4sense-bcu1_flashstart)
# Debug 4TE and Debug TS_ARM link the Release builds of sblib and logger as in MCUXpresso
# (RELEASE_LIBRARIES),
# CMSIS_CORE_LPC11xx in its Debug build.
foreach(variant ${APP_VARIANTS})
    string(REPLACE "|" ";" _parts "${variant}")
    string(REPLACE "," ";" _parts "${_parts}")
    list(GET _parts 0 _name)
    list(REMOVE_AT _parts 0)
    set(_args
        FLASH_END ${APP_FLASH_END}
        VERSION ${APP_SW_VERSION}
        SOURCES ${4SENSE_BCU1_SRC}
        INCLUDE_DIRECTORIES
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${SBLPC_DIR}/inc
            ${SBLIB_PATH}/inc
        DEFINES ${APP_COMMON_DEFINES} ${_parts}
        LIBRARIES CMSIS_CORE_LPC11xx_arm logger_arm sblib_arm
    )
    sb_lpc11xx_add_app_variant(${_name} ${_args} RELEASE_LIBRARIES logger_arm sblib_arm)
    if(APP_BUILD_FLASHSTART)
        sb_lpc11xx_add_app_variant(${_name} ${_args} FLASH_START ${APP_FLASHSTART_ADDRESS})
    endif()
endforeach()

# out knx2header target
# the 2nd and 3rd command is so cmake gets that its been built
add_custom_command(OUTPUT src/params.h
        COMMAND knx2header -c ${CMAKE_SOURCE_DIR}/resources/conf.py
        COMMAND mkdir -p ${CMAKE_BINARY_DIR}/src
        COMMAND cp ${CMAKE_SOURCE_DIR}/src/params.h ${CMAKE_BINARY_DIR}/src/params.h
        DEPENDS conf.py)

# this force builds params.h and a debug version
add_custom_target(knxheader-dbg
        COMMAND knx2header -c ${CMAKE_SOURCE_DIR}/resources/conf.py
        COMMAND knx2header -d -o ${CMAKE_SOURCE_DIR}/test.h
        -t ${CMAKE_SOURCE_DIR}/test.cpp -c ${CMAKE_SOURCE_DIR}/resources/conf.py
        )

add_custom_target(knxclean
        COMMAND rm -f ${CMAKE_SOURCE_DIR}/test.*
        ${CMAKE_SOURCE_DIR}/src/params.*
        ${CMAKE_BINARY_DIR}/src/params.*
        ${CMAKE_SOURCE_DIR}/*.pyc)
