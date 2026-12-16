cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(in4-bcu2 LANGUAGES C CXX VERSION 0.02)

# Common part of the LPC11xx apps: sblib, CMSIS_CORE_LPC11xx, lpc11xx_firmware.cmake, definitions
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/lpc11xx_app.cmake)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project
# (MFlash32 = 0xF000)
set(IN4_FLASH_END "0xF000" CACHE STRING
    "End of the flash area usable for code (start of the UserEeprom sector)")
set(IN4_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(in4-bcu2.cmake)

# Firmware as the Debug and Release configurations of the MCUXpresso project (no further variants),
# target in4-bcu2 and in4-bcu2_all, artifacts in4-bcu2_v<version>.axf (+ .map, .hex, .bin)
sb_lpc11xx_add_app_variant(""
    FLASH_END ${IN4_FLASH_END}
    VERSION ${IN4_SW_VERSION}
    SOURCES ${IN4_BCU2_SRC}
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
    DEFINES
        ${SB_LPC11XX_APP_DEFINES}
        CPP_USE_HEAP
    LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
)
