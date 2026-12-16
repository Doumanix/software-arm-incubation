cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(USB-IF_Knx LANGUAGES C CXX VERSION 1.10)

# Common part of the LPC11xx apps: sblib, CMSIS_CORE_LPC11xx, lpc11xx_firmware.cmake, definitions
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/lpc11xx_app.cmake)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project
# (MFlash64 = 0xF000)
set(USB_IF_KNX_FLASH_END "0xF000" CACHE STRING
    "End of the flash area usable for code (start of the UserEeprom sector)")
set(USB_IF_KNX_SW_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(USB-IF_Knx.cmake)

# Firmware as the Debug and Release configurations of the MCUXpresso project (no further variants),
# target USB-IF_Knx and USB-IF_Knx_all, artifacts USB-IF_Knx_v<version>.axf (+ .map, .hex, .bin)
sb_lpc11xx_add_app_variant(""
    FLASH_END ${USB_IF_KNX_FLASH_END}
    VERSION ${USB_IF_KNX_SW_VERSION}
    SOURCES ${USB_IF_KNX_SRC} ${USB_IF_KNX_COMMON_SRC}
    # include order as in the MCUXpresso project
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
        ${CMAKE_CURRENT_SOURCE_DIR}/../USB-IF_common
        ${SBLIB_PATH}/inc
        ${SBLPC_DIR}/inc
    DEFINES
        ${SB_LPC11XX_APP_DEFINES}
        CPP_USE_HEAP
    # library order as in the MCUXpresso project
    LIBRARIES sblib_arm CMSIS_CORE_LPC11xx_arm
)
