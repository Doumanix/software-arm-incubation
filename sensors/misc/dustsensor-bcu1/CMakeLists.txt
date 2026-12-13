cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(dustsensor-bcu1 LANGUAGES C CXX VERSION 1.10)

# Common part of the LPC11xx apps: sblib, CMSIS_CORE_LPC11xx, lpc11xx_firmware.cmake, definitions
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/lpc11xx_app.cmake)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project
# (MFlash64 = 0xF000)
set(DUSTSENSOR_FLASH_END "0xF000" CACHE STRING
    "End of the flash area usable for code (start of the UserEeprom sector)")
set(DUSTSENSOR_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(dustsensor-bcu1.cmake)

# Firmware as the Debug and Release configurations of the MCUXpresso project (no further variants),
# target dustsensor-bcu1 and dustsensor-bcu1_all, artifacts dustsensor-bcu1_v<version>.axf (+ .map,
# .hex, .bin)
sb_lpc11xx_add_app_variant(""
    FLASH_END ${DUSTSENSOR_FLASH_END}
    VERSION ${DUSTSENSOR_SW_VERSION}
    SOURCES ${DUSTSENSOR_BCU1_SRC}
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
    DEFINES
        ${SB_LPC11XX_APP_DEFINES}
        CPP_USE_HEAP
        BCU_TYPE=10
    LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
)
