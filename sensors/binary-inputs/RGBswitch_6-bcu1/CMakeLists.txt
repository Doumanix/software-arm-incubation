cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and, for LPC1115, the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(RGBswitch_6-bcu1 LANGUAGES C CXX VERSION 1.12)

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
set(RGBSWITCH_FLASH_END "0xF000" CACHE STRING "End of the flash area usable for code (start of the UserEeprom sector)")
set(RGBSWITCH_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(RGBswitch_6-bcu1.cmake)
# Own start-up code and linker script, MCUXpresso uses the same start-up code via src/lpc11xx
include(${SBLIB_PATH}/../lpc11xx/lpc11xx_firmware.cmake)

# Definitions of all configurations (as in the MCUXpresso build configurations)
set(RGBSWITCH_COMMON_DEFINES
    __USE_CMSIS=CMSIS_CORE_LPC11xx
    __LPC11XX__
    __NEWLIB__
    CORE_M0
    CPP_USE_HEAP
    $<$<CONFIG:Debug>:DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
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

# Firmware as the configurations of the MCUXpresso project (sb_lpc11xx_add_app_variant() in lpc11xx/lpc11xx_firmware.cmake):
#   Debug and Release (board __LPC11XX_GNAXBOARD__): target RGBswitch_6-bcu1 in RGBswitch_6-bcu1_all, from 0x0
#   Flashstart 0x3000 Release (board __LPC11XX_IO16__): target RGBswitch_6-bcu1_Flashstart_0x3000 in RGBswitch_6-bcu1_flashstart, Release only
# Artifacts <target>_v<version>.axf (+ .map, .hex, .bin)
sb_lpc11xx_add_app_variant("" ${_args}
    DEFINES ${RGBSWITCH_COMMON_DEFINES} __LPC11XX_GNAXBOARD__
)
sb_lpc11xx_add_app_variant("" ${_args}
    FLASH_START 0x3000
    DEFINES ${RGBSWITCH_COMMON_DEFINES} __LPC11XX_IO16__
)
