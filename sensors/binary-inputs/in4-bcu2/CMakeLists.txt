cmake_minimum_required(VERSION 3.28)

# Target microcontroller. RP2350: separate build in in4-bcu2-rp2350.cmake (Pico SDK).
set(SBLIB_MCU "LPC1115" CACHE STRING "Target microcontroller (LPC1115, RP2350)")
set_property(CACHE SBLIB_MCU PROPERTY STRINGS LPC1115 RP2350)
if(SBLIB_MCU STREQUAL "RP2350")
    include(${CMAKE_CURRENT_LIST_DIR}/in4-bcu2-rp2350.cmake)
    return()
endif()

project(in4-bcu2 LANGUAGES C CXX VERSION 0.02)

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
if(NOT EXISTS "${SB_COMMON_DIR}/lpc11xx")
    message(FATAL_ERROR "common directory not found. Check setting of SB_COMMON_DIR (${SB_COMMON_DIR})")
endif()
if(NOT CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "Unknown architecture. Only cross-compiling for ARM is supported.")
endif()

add_subdirectory(${SBLIB_PATH} sblib_arm)
add_subdirectory(${SBLPC_DIR} CMSIS_CORE_LPC11xx_arm)

# The last flash sector (4 KB) holds the sblib UserEeprom, as configured in the MCUXpresso project (MFlash32 = 0xF000)
set(IN4_FLASH_END "0xF000" CACHE STRING "End of the flash area usable for code (start of the UserEeprom sector)")
set(IN4_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(in4-bcu2.cmake)
# Own start-up code and linker script, MCUXpresso uses the same start-up code via src/lpc11xx
include(${SB_COMMON_DIR}/lpc11xx/lpc11xx_firmware.cmake)

# Firmware as the Debug and Release configurations of the MCUXpresso project
set(target "${PROJECT_NAME}")

add_executable(${target} ${IN4_BCU2_SRC})
set_target_properties(${target} PROPERTIES
    OUTPUT_NAME "${target}_v${IN4_SW_VERSION}"
    SUFFIX ".axf"
)
target_include_directories(${target} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${SBLPC_DIR}/inc
    ${SBLIB_PATH}/inc
)
target_compile_definitions(${target} PRIVATE
    __USE_CMSIS=CMSIS_CORE_LPC11xx
    __LPC11XX__
    __NEWLIB__
    CORE_M0
    CPP_USE_HEAP
    $<$<CONFIG:Debug>:DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)
target_compile_options(${target} PRIVATE
    $<$<CONFIG:Debug>:-O0>
    $<$<NOT:$<CONFIG:Debug>>:-Os>
)
target_link_libraries(${target} PRIVATE CMSIS_CORE_LPC11xx_arm sblib_arm)
# Linker script, .map, .hex, .bin and CRP check
sb_lpc11xx_firmware(${target} ${IN4_FLASH_END})
add_custom_target(${PROJECT_NAME}_all DEPENDS ${target})
