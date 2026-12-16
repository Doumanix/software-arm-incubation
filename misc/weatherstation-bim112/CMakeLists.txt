cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/sblib_repo.cmake)

project(weatherstation-bim112 LANGUAGES C CXX VERSION 0.01)

# Common part of the LPC11xx apps: sblib, CMSIS_CORE_LPC11xx, lpc11xx_firmware.cmake, definitions
include(${CMAKE_CURRENT_LIST_DIR}/../../cmake/lpc11xx_app.cmake)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project
# (MFlash64 = 0xF000)
set(WEATHERSTATION_FLASH_END "0xF000" CACHE STRING
    "End of the flash area usable for code (start of the UserEeprom sector)")
set(WEATHERSTATION_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(weatherstation-bim112.cmake)

# Firmware as the Debug and Release configurations of the MCUXpresso project (no further variants),
# target weatherstation-bim112 and weatherstation-bim112_all, artifacts
# weatherstation-bim112_v<version>.axf (+ .map, .hex, .bin)
sb_lpc11xx_add_app_variant(""
    FLASH_END ${WEATHERSTATION_FLASH_END}
    VERSION ${WEATHERSTATION_SW_VERSION}
    SOURCES ${WEATHERSTATION_BIM112_SRC}
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
    DEFINES
        ${SB_LPC11XX_APP_DEFINES}
        CPP_USE_HEAP
    LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
)
