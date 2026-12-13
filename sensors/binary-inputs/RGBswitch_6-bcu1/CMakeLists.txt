cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(RGBswitch_6-bcu1 LANGUAGES C CXX VERSION 1.12)

# Common part of the LPC11xx apps: sblib, CMSIS_CORE_LPC11xx, lpc11xx_firmware.cmake, definitions
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/lpc11xx_app.cmake)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project
# (MFlash64 = 0xF000)
set(RGBSWITCH_FLASH_END "0xF000" CACHE STRING
    "End of the flash area usable for code (start of the UserEeprom sector)")
set(RGBSWITCH_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(RGBswitch_6-bcu1.cmake)

# Definitions of all configurations (as in the MCUXpresso build configurations)
set(RGBSWITCH_COMMON_DEFINES
    ${SB_LPC11XX_APP_DEFINES}
    CPP_USE_HEAP
)
set(_args
    FLASH_END ${RGBSWITCH_FLASH_END}
    VERSION ${RGBSWITCH_SW_VERSION}
    SOURCES ${RGBSWITCH_6_BCU1_SRC}
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SBLPC_DIR}/inc
        ${SBLIB_PATH}/inc
    LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
)

# Firmware as the configurations of the MCUXpresso project (sb_lpc11xx_add_app_variant() in
# lpc11xx/lpc11xx_firmware.cmake):
#   Debug and Release (board __LPC11XX_GNAXBOARD__): target RGBswitch_6-bcu1 in
#   RGBswitch_6-bcu1_all, from 0x0
#   Flashstart 0x3000 Release (board __LPC11XX_IO16__): target RGBswitch_6-bcu1_Flashstart_0x3000 in
#   RGBswitch_6-bcu1_flashstart, Release only
# Artifacts <target>_v<version>.axf (+ .map, .hex, .bin)
sb_lpc11xx_add_app_variant("" ${_args}
    DEFINES ${RGBSWITCH_COMMON_DEFINES} __LPC11XX_GNAXBOARD__
)
sb_lpc11xx_add_app_variant("" ${_args}
    FLASH_START 0x3000
    DEFINES ${RGBSWITCH_COMMON_DEFINES} __LPC11XX_IO16__
)
