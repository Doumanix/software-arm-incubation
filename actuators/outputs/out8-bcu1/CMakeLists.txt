cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(out8-bcu1 LANGUAGES C CXX VERSION 5.12)

# Common part of the LPC11xx apps: sblib, CMSIS_CORE_LPC11xx, lpc11xx_firmware.cmake, definitions
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/lpc11xx_app.cmake)

set(SB_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../common" CACHE PATH
    "Path to the incubation 'common' directory")
if(NOT EXISTS "${SB_COMMON_DIR}/bus_voltage")
    message(FATAL_ERROR "common directory not found. Check setting of SB_COMMON_DIR "
                        "(${SB_COMMON_DIR})")
endif()

# Build options
option(OUT8_BUILD_FLASHSTART
    "Additionally build all variants for use with the Selfbus bootloader" ON)
set(OUT8_FLASHSTART_ADDRESS "0x3000" CACHE STRING
    "Application start address when used with the Selfbus bootloader")
# Code ends below the bus fail storage (NonVolatileSetting at 0xEE00, src/app_main.cpp); the last
# flash sector
# (4 KB from 0xF000) holds the sblib UserEeprom.
set(OUT8_FLASH_END "0xEE00" CACHE STRING
    "End of the flash area usable for code (start of the bus fail storage)")
set(OUT8_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(out8-bcu1.cmake)

# definitions for all variants (as in the MCUXpresso build configurations)
set(OUT8_COMMON_DEFINES
    ${SB_LPC11XX_APP_DEFINES}
    CPP_USE_HEAP
    OUT8
)

set(_common_sources "")
foreach(src ${OUT8_BCU1_COMMON_SRC})
    list(APPEND _common_sources "${SB_COMMON_DIR}/${src}")
endforeach()

# Build variants of the MCUXpresso project (name = configuration name without Debug/Release)
#   o8: out8, 4t/2t: 4MU / 2MU controller, v103: 2MU controller <= v1.03,
#   bf: bus fail detection, ha: hand actuation, bi: bi-stable relays
#   Format: "<name>|<define>,<define>,..."
# Not built with CMake: the MCUXpresso configuration "Flashstart 0x7000 Debug o8 4t ha". In Debug it
# links the Release
# build of the sblib, which the CMake build of this app does not offer.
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

# One firmware target per variant, <project>_<variant>[_Flashstart_<address>]
# (sb_lpc11xx_add_app_variant() in
# lpc11xx/lpc11xx_firmware.cmake): standalone from 0x0, Debug and Release (target out8-bcu1_all),
# and with
# OUT8_BUILD_FLASHSTART for the Selfbus bootloader from OUT8_FLASHSTART_ADDRESS, Release only
# (target out8-bcu1_flashstart)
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
