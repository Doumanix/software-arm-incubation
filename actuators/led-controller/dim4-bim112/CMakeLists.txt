cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(dim4-bim112 LANGUAGES C CXX VERSION 1.00)

# Common part of the LPC11xx apps: sblib, CMSIS_CORE_LPC11xx, lpc11xx_firmware.cmake, definitions
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/lpc11xx_app.cmake)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project
# (MFlash64 = 0xF000)
set(DIM4_FLASH_END "0xF000" CACHE STRING
    "End of the flash area usable for code (start of the UserEeprom sector)")
set(DIM4_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(dim4-bim112.cmake)

# Firmware as the Debug and Release configurations of the MCUXpresso project (no further variants),
# target dim4-bim112 and dim4-bim112_all, artifacts dim4-bim112_v<version>.axf (+ .map, .hex, .bin).
# The Debug image does not fit into the flash with the sblib built with -O0, the presets build
# Release only
# TS_ARM and LED4 (build variable num_inputs) as in the MCUXpresso build configurations
sb_lpc11xx_add_app_variant(""
    FLASH_END ${DIM4_FLASH_END}
    VERSION ${DIM4_SW_VERSION}
    SOURCES ${DIM4_BIM112_SRC}
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
    DEFINES
        ${SB_LPC11XX_APP_DEFINES}
        CPP_USE_HEAP
        TS_ARM
        LED4
    LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
)
