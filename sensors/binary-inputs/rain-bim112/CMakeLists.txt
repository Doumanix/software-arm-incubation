cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and, for LPC1115, the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(rain-bim112 LANGUAGES C CXX VERSION 1.00)

set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Enable verbose output from the build system")
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT EXISTS "${SBLIB_PATH}")
    message(FATAL_ERROR "sblib project not found. Check setting of SB_PATH_TO_SBLIB_REPO/SBLIB_PATH (${SBLIB_PATH})")
endif()
if(NOT EXISTS "${SBLPC_DIR}")
    message(FATAL_ERROR "CMSIS_CORE_LPC11xx project not found. Check setting of SBLPC_DIR (${SBLPC_DIR})")
endif()
if(NOT EXISTS "${SBLIB_PATH}/../lpc11xx")
    message(FATAL_ERROR "lpc11xx not found in the sblib repository. Check setting of SBLIB_PATH (${SBLIB_PATH})")
endif()
if(NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Unknown architecture. Only cross-compiling for ARM is supported.")
endif()

add_subdirectory(${SBLIB_PATH} sblib_arm)
add_subdirectory(${SBLPC_DIR} CMSIS_CORE_LPC11xx_arm)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project (MFlash64 = 0xF000)
set(APP_FLASH_END "0xF000" CACHE STRING "End of the flash area usable for code (start of the UserEeprom sector)")
set(APP_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names (sw_version of the MCUXpresso project)")

include(rain-bim112.cmake)
# Absolute paths as before with file(GLOB): src/params.h is also the OUTPUT of the knx2header command below
list(TRANSFORM RAIN_BIM112_SRC PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
# Own start-up code and linker script, MCUXpresso uses the same start-up code via src/lpc11xx
include(${SBLIB_PATH}/../lpc11xx/lpc11xx_firmware.cmake)
# Serial logger (serPrintf()) of the sblib repository, as the MCUXpresso project "logger" (-llogger)
sb_lpc11xx_add_logger()
# Debug links the sblib built with -Og (SBLIB_ARM_DEBUG_OG, also for logger_arm), with -O0 the Debug image does not
# fit into the flash
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_debug_og.cmake)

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

# One firmware target per configuration of the MCUXpresso project (sb_lpc11xx_add_app_variant() in
# lpc11xx/lpc11xx_firmware.cmake), artifacts
# rain-bim112_v<version>.axf (+ .map, .hex, .bin):
# Debug and Release from 0x0 (target rain-bim112_all)
set(_args
    FLASH_END ${APP_FLASH_END}
    VERSION ${APP_SW_VERSION}
    SOURCES ${RAIN_BIM112_SRC}
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
    DEFINES ${APP_COMMON_DEFINES}
    LIBRARIES CMSIS_CORE_LPC11xx_arm logger_arm ${SBLIB_ARM_DEBUG_OG}
)
sb_lpc11xx_add_app_variant("" ${_args})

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
