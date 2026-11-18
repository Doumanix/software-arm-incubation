cmake_minimum_required(VERSION 3.28)

# Target microcontroller. RP2350: separate build in out8-bcu1-rp2350.cmake (Pico SDK).
set(SBLIB_MCU "LPC1115" CACHE STRING "Target microcontroller (LPC1115, RP2350)")
set_property(CACHE SBLIB_MCU PROPERTY STRINGS LPC1115 RP2350)
if(SBLIB_MCU STREQUAL "RP2350")
    include(${CMAKE_CURRENT_LIST_DIR}/out8-bcu1-rp2350.cmake)
    return()
endif()

project(out8-bcu1 LANGUAGES C CXX VERSION 5.12)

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
if(NOT EXISTS "${SB_COMMON_DIR}/bus_voltage")
    message(FATAL_ERROR "common directory not found. Check setting of SB_COMMON_DIR (${SB_COMMON_DIR})")
endif()
if(NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Unknown architecture. Only cross-compiling for ARM is supported.")
endif()

add_subdirectory(${SBLIB_PATH} sblib_arm)
add_subdirectory(${SBLPC_DIR} CMSIS_CORE_LPC11xx_arm)

# Build options
option(OUT8_BUILD_FLASHSTART "Additionally build all variants for use with the Selfbus bootloader" ON)
set(OUT8_FLASHSTART_ADDRESS "0x3000" CACHE STRING "Application start address when used with the Selfbus bootloader")
# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project (MFlash64 = 0xF000)
set(OUT8_FLASH_END "0xF000" CACHE STRING "End of the flash area usable for code (start of the UserEeprom sector)")
set(OUT8_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(out8-bcu1.cmake)

# definitions for all variants (as in the MCUXpresso build configurations)
set(OUT8_COMMON_DEFINES
    __USE_CMSIS=CMSIS_CORE_LPC11xx
    __LPC11XX__
    __NEWLIB__
    CORE_M0
    CPP_USE_HEAP
    OUT8
    $<$<CONFIG:Debug>:DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

set(_common_sources "")
foreach(src ${OUT8_BCU1_COMMON_SRC})
    list(APPEND _common_sources "${SB_COMMON_DIR}/${src}")
endforeach()

include(${SB_COMMON_DIR}/lpc11xx/lpc11xx_firmware.cmake)
# Start-up code and C library hooks from common/lpc11xx (sb_lpc11xx_firmware()) in place of the own copies in src/,
# the position in the source list keeps the link order and with it the images
list(TRANSFORM OUT8_BCU1_SRC REPLACE "^src/(libc_stubs|startup_lpc11xx)\\.cpp$" "${SB_LPC11XX_DIR}/\\1.cpp")

# Build variants of the MCUXpresso project (name = configuration name without Debug/Release)
#   o8: out8, 4t/2t: 4MU / 2MU controller, v103: 2MU controller <= v1.03,
#   bf: bus fail detection, ha: hand actuation, bi: bi-stable relays
#   Format: "<name>|<define>,<define>,..."
set(OUT8_VARIANTS
    "o8_4t|TE4"
    "o8_4t_bf|TE4,BUSFAIL"
    "o8_4t_ha|TE4,HAND_ACTUATION"
    "o8_4t_bf_ha|TE4,HAND_ACTUATION,BUSFAIL"
    "o8_4t_bi|TE4,BI_STABLE"
    "o8_4t_ha_bi|TE4,BI_STABLE,HAND_ACTUATION"
    "o8_4t_bf_ha_bi|TE4,BI_STABLE,HAND_ACTUATION,BUSFAIL"
    "o8_2t_v103_bf_ha|MU2_V103,HAND_ACTUATION,BUSFAIL"
)

# One firmware target per variant with the names of the MCUXpresso artifacts (sb_lpc11xx_add_app_variant() in
# common/lpc11xx/lpc11xx_firmware.cmake): standalone from 0x0, Debug and Release (target out8-bcu1_all), and with
# OUT8_BUILD_FLASHSTART for the Selfbus bootloader from OUT8_FLASHSTART_ADDRESS, Release only (target out8-bcu1_flashstart)
foreach(variant ${OUT8_VARIANTS})
    string(REPLACE "|" ";" _parts "${variant}")
    string(REPLACE "," ";" _parts "${_parts}")
    list(GET _parts 0 _name)
    list(REMOVE_AT _parts 0)
    set(_args
        FLASH_END ${OUT8_FLASH_END}
        VERSION ${OUT8_SW_VERSION}
        SOURCES ${OUT8_BCU1_SRC} ${_common_sources}
        INCLUDE_DIRECTORIES
            ${CMAKE_CURRENT_SOURCE_DIR}/inc
            ${SB_COMMON_DIR}/bus_voltage
            ${SB_COMMON_DIR}/hand-actuation
            ${SBLPC_DIR}/inc
            ${SBLIB_PATH}/inc
        DEFINES ${OUT8_COMMON_DEFINES} ${_parts}
        LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
    )
    sb_lpc11xx_add_app_variant(${_name} ${_args})
    if(OUT8_BUILD_FLASHSTART)
        sb_lpc11xx_add_app_variant(${_name} ${_args} FLASH_START ${OUT8_FLASHSTART_ADDRESS})
    endif()
endforeach()
