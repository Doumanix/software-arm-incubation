cmake_minimum_required(VERSION 3.28)

project(in16-bim112 LANGUAGES C CXX VERSION 1.12)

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

# Build options
option(IN16_BUILD_FLASHSTART "Additionally build the Flashstart variants for use with the Selfbus bootloader" ON)
set(IN16_FLASHSTART_ADDRESS "0x3000" CACHE STRING "Application start address when used with the Selfbus bootloader")
# Flash end and stack reserve as in linkscripts/in16-bim112_mcux_*.ld of the MCUXpresso project
# (MFlash64 up to 0xF000, the last flash sector holds the sblib UserEeprom; __StackSize = 0x400)
set(IN16_FLASH_END "0xF000" CACHE STRING "End of the flash area usable for code (start of the UserEeprom sector)")
set(IN16_STACK_SIZE "0x400" CACHE STRING "Stack reserve, the heap stays below it")
set(IN16_SW_VERSION "${PROJECT_VERSION}" CACHE STRING "Software version used in the artifact names (keep in sync with APP_VERSION in app_main.cpp)")

include(in16-bim112.cmake)
# Own start-up code and linker script, MCUXpresso uses the same start-up code via src/lpc11xx
include(${SB_COMMON_DIR}/lpc11xx/lpc11xx_firmware.cmake)

# definitions for all variants (as in the MCUXpresso build configurations)
set(IN16_COMMON_DEFINES
    __USE_CMSIS=CMSIS_CORE_LPC11xx
    __LPC11XX__
    __NEWLIB__
    CORE_M0
    CPP_USE_HEAP
    $<$<CONFIG:Debug>:DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
)

# Build variants of the MCUXpresso project (name = configuration name without Debug/Release, spaces as "_")
#   BI4/BI8/BI16: binary inputs (NUM_INPUTS), UI6: universal interface with LEDs (LED),
#   TS_ARM/4TE: controller, Fused_IOs: controller with fused IOs (FUSED_IO, __LPC11XX_FUSED_IO__),
#   inverted: inverted inputs (INVERT)
#   Format: "<name>|<flashstart>|<define>,<define>,..."
#   <flashstart>: FS = also as Flashstart variant (MCUXpresso "Flashstart 0x3000 Release <name>"), - = standalone only
# Debug in MCUXpresso only for BI16_TS_ARM, BI16_TS_ARM_inverted, BI16_4TE, BI16_4TE_inverted, BI8_TS_ARM, BI8_4TE,
# BI16_Fused_IOs and all UI6 variants; CMake builds every standalone variant in Debug and Release.
set(IN16_VARIANTS
    "BI4_TS_ARM|-|TS_ARM,NUM_INPUTS=4"
    "BI4_TS_ARM_inverted|-|TS_ARM,NUM_INPUTS=4,INVERT"
    "BI8_TS_ARM|FS|TS_ARM,NUM_INPUTS=8"
    "BI8_TS_ARM_inverted|-|TS_ARM,NUM_INPUTS=8,INVERT"
    "BI8_4TE|FS|TE4,NUM_INPUTS=8"
    "BI8_4TE_inverted|-|TE4,NUM_INPUTS=8,INVERT"
    "BI16_TS_ARM|FS|TS_ARM,NUM_INPUTS=16"
    "BI16_TS_ARM_inverted|-|TS_ARM,NUM_INPUTS=16,INVERT"
    "BI16_4TE|-|TE4,NUM_INPUTS=16"
    "BI16_4TE_inverted|-|TE4,NUM_INPUTS=16,INVERT"
    "BI16_Fused_IOs|FS|FUSED_IO,__LPC11XX_FUSED_IO__,NUM_INPUTS=16"
    "UI6_TS_ARM|FS|TS_ARM,NUM_INPUTS=6,LED"
    "UI6_TS_ARM_inverted|FS|TS_ARM,NUM_INPUTS=6,LED,INVERT"
    "UI6_Fused_IOs|FS|FUSED_IO,__LPC11XX_FUSED_IO__,NUM_INPUTS=6,LED"
    "UI6_Fused_IOs_inverted|FS|FUSED_IO,__LPC11XX_FUSED_IO__,NUM_INPUTS=6,LED,INVERT"
)

# One firmware target per variant with the names of the MCUXpresso artifacts (sb_lpc11xx_add_app_variant() in
# common/lpc11xx/lpc11xx_firmware.cmake): standalone from 0x0, Debug and Release (target in16-bim112_all), and with
# IN16_BUILD_FLASHSTART for the Selfbus bootloader from IN16_FLASHSTART_ADDRESS, Release only (target in16-bim112_flashstart)
foreach(variant ${IN16_VARIANTS})
    string(REPLACE "|" ";" _parts "${variant}")
    string(REPLACE "," ";" _parts "${_parts}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _flashstart)
    list(REMOVE_AT _parts 0 1)
    set(_args
        FLASH_END ${IN16_FLASH_END}
        STACK_SIZE ${IN16_STACK_SIZE}
        VERSION ${IN16_SW_VERSION}
        SOURCES ${IN16_BIM112_SRC}
        # include order as in the MCUXpresso project
        INCLUDE_DIRECTORIES
            ${SBLPC_DIR}/inc
            ${SBLIB_PATH}/inc
            ${CMAKE_CURRENT_SOURCE_DIR}/inc
        DEFINES ${IN16_COMMON_DEFINES} ${_parts}
        LIBRARIES CMSIS_CORE_LPC11xx_arm sblib_arm
    )
    sb_lpc11xx_add_app_variant(${_name} ${_args})
    if(IN16_BUILD_FLASHSTART AND _flashstart STREQUAL "FS")
        sb_lpc11xx_add_app_variant(${_name} ${_args} FLASH_START ${IN16_FLASHSTART_ADDRESS})
    endif()
endforeach()
