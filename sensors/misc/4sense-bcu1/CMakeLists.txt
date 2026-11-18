cmake_minimum_required(VERSION 3.28)

project(4sense-bcu1 LANGUAGES C CXX VERSION 1.10)

set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Enable verbose output from the build system")
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Path to the sblib repository. Relative paths are relative to this directory.
set(SB_PATH_TO_SBLIB_REPO "../../../software-arm-lib" CACHE PATH "Path to the sblib repository (e.g. /home/user/sblib).
 This is used to set SBLIB_PATH and SBLPC_DIR based on the expected structure of the sblib repository.")
if(IS_ABSOLUTE "${SB_PATH_TO_SBLIB_REPO}")
    set(_sblib_repo "${SB_PATH_TO_SBLIB_REPO}")
else()
    set(_sblib_repo "${CMAKE_CURRENT_SOURCE_DIR}/${SB_PATH_TO_SBLIB_REPO}")
endif()
set(SBLPC_DIR "${_sblib_repo}/vendor/CMSIS_CORE_LPC11xx" CACHE PATH "Path to the 'CMSIS_CORE_LPC11xx' directory")
set(SBLIB_PATH "${_sblib_repo}/sblib" CACHE PATH "Path to the sblib")
set(SB_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../common" CACHE PATH "Path to the incubation 'common' directory")

# Toolchain file is set in CMakePresets.json or on command line
if(CMAKE_CROSSCOMPILING AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    message(FATAL_ERROR "Cross-compiling but CMAKE_TOOLCHAIN_FILE not set. Set in CMakePresets.json or configure with -DCMAKE_TOOLCHAIN_FILE=<path to>/arm-none-eabi_mcuxpresso.cmake")
endif()
if(CMAKE_CROSSCOMPILING AND DEFINED CMAKE_TOOLCHAIN_FILE AND NOT EXISTS "${CMAKE_TOOLCHAIN_FILE}")
    message(FATAL_ERROR "Toolchain file does not exist: ${CMAKE_TOOLCHAIN_FILE}")
endif()
if(NOT EXISTS "${SBLIB_PATH}")
    message(FATAL_ERROR "sblib project not found. Check setting of SB_PATH_TO_SBLIB_REPO/SBLIB_PATH (${SBLIB_PATH})")
endif()
if(NOT EXISTS "${SBLPC_DIR}")
    message(FATAL_ERROR "CMSIS_CORE_LPC11xx project not found. Check setting of SBLPC_DIR (${SBLPC_DIR})")
endif()
if(NOT EXISTS "${SB_COMMON_DIR}/lpc11xx")
    message(FATAL_ERROR "common directory not found. Check setting of SB_COMMON_DIR (${SB_COMMON_DIR})")
endif()
if(NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Unknown architecture. Only cross-compiling for ARM is supported.")
endif()

add_subdirectory(${SBLIB_PATH} sblib_arm)
add_subdirectory(${SBLPC_DIR} CMSIS_CORE_LPC11xx_arm)

# Build options
option(APP_BUILD_FLASHSTART "Additionally build the Release variants for use with the Selfbus bootloader" ON)
set(APP_FLASHSTART_ADDRESS "0x3000" CACHE STRING "Application start address when used with the Selfbus bootloader")
# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project (MFlash64 = 0xF000)
set(APP_FLASH_END "0xF000" CACHE STRING "End of the flash area usable for code (start of the UserEeprom sector)")
set(APP_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names (sw_version of the MCUXpresso project)")

include(4sense-bcu1.cmake)
# Absolute paths as before with file(GLOB): src/params.h is also the OUTPUT of the knx2header command below
list(TRANSFORM 4SENSE_BCU1_SRC PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
# Own start-up code and linker script, MCUXpresso uses the same start-up code via src/lpc11xx
include(${SB_COMMON_DIR}/lpc11xx/lpc11xx_firmware.cmake)
# Serial logger (serPrintf()) of the sblib repository, as the MCUXpresso project "logger" (-llogger)
sb_lpc11xx_add_logger()

# Definitions for all variants (as in the MCUXpresso build configurations)
set(APP_COMMON_DEFINES
    __USE_CMSIS=CMSIS_CORE_LPC11xx
    __LPC11XX__
    __NEWLIB__
    CORE_M0
    $<$<CONFIG:Debug>:DEBUG>
    $<$<CONFIG:Debug>:LOGGING>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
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
# common/lpc11xx/lpc11xx_firmware.cmake), artifacts
# 4sense-bcu1[_Flashstart_<address>]_<variant>_v<version>.axf (+ .map, .hex, .bin):
# standalone from 0x0, Debug and Release (target 4sense-bcu1_all), and with APP_BUILD_FLASHSTART for the
# Selfbus bootloader from APP_FLASHSTART_ADDRESS, Release only (target 4sense-bcu1_flashstart)
# Debug 4TE and Debug TS_ARM do not fit (flash overflow by 5780 B) and are not in the workflow preset build-arm-all:
# MCUXpresso links these configurations with the Release builds of sblib and logger, CMake with the Debug builds.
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
    sb_lpc11xx_add_app_variant(${_name} ${_args})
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
