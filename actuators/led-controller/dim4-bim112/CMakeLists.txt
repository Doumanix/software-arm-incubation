cmake_minimum_required(VERSION 3.28)

# Path to the sblib repository and, for LPC1115, the toolchain file of the same library
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_repo.cmake)

project(dim4-bim112 LANGUAGES C CXX VERSION 1.00)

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
# Debug links the sblib built with -Og (SBLIB_ARM_DEBUG_OG), with -O0 the Debug image does not fit into the flash
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/sblib_debug_og.cmake)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project (MFlash64 = 0xF000)
set(DIM4_FLASH_END "0xF000" CACHE STRING "End of the flash area usable for code (start of the UserEeprom sector)")
set(DIM4_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(dim4-bim112.cmake)
# Own start-up code and linker script in all configurations. MCUXpresso uses the same start-up code via src/lpc11xx
# in its Debug and Release configurations
include(${SBLIB_PATH}/../lpc11xx/lpc11xx_firmware.cmake)

# Firmware as the Debug and Release configurations of the MCUXpresso project (no further variants),
# target dim4-bim112 and dim4-bim112_all, artifacts dim4-bim112_v<version>.axf (+ .map, .hex, .bin).
# Debug links sblib_arm_og (-Og) and fits in flash: 47260 of 61440 B (FLASH_END 0xF000), 14180 B spare (GCC
# 14.2.1, measured on 11.12.2026). The workflow build-arm-all builds Release only, Debug stays the preset debug-arm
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
        __USE_CMSIS=CMSIS_CORE_LPC11xx
        __LPC11XX__
        __NEWLIB__
        CORE_M0
        CPP_USE_HEAP
        TS_ARM
        LED4
        $<$<CONFIG:Debug>:DEBUG>
        $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
    LIBRARIES CMSIS_CORE_LPC11xx_arm ${SBLIB_ARM_DEBUG_OG}
)
